//////////////////////////////////////////////////////////////////////////
//
//  Copyright (c) 2023, Cinesite VFX Ltd. All rights reserved.
//
//  Redistribution and use in source and binary forms, with or without
//  modification, are permitted provided that the following conditions are
//  met:
//
//     * Redistributions of source code must retain the above copyright
//       notice, this list of conditions and the following disclaimer.
//
//     * Redistributions in binary form must reproduce the above copyright
//       notice, this list of conditions and the following disclaimer in the
//       documentation and/or other materials provided with the distribution.
//
//     * Neither the name of Image Engine Design nor the names of any
//       other contributors to this software may be used to endorse or
//       promote products derived from this software without specific prior
//       written permission.
//
//  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS
//  IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
//  THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
//  PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
//  CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
//  EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
//  PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
//  PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
//  LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
//  NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
//  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
//////////////////////////////////////////////////////////////////////////

#include "IECoreUSD/DataAlgo.h"
#include "IECoreUSD/ObjectAlgo.h"

#include "IECoreVDB/VDBObject.h"

#include "IECore/MessageHandler.h"
#include "IECore/SimpleTypedData.h"

IECORE_PUSH_DEFAULT_VISIBILITY
#include "pxr/usd/usdVol/volume.h"
#include "pxr/usd/usdVol/openVDBAsset.h"
IECORE_POP_DEFAULT_VISIBILITY

using namespace pxr;
using namespace IECore;
using namespace IECoreScene;
using namespace IECoreUSD;

// Overview
// ========
//
// The closest analogue to `UsdVolVolume` in Cortex is `IECoreVDB::VDBObject`.
// UsdVol provides schemas for referencing volume files on disk, one of which
// is `OpenVDBAsset`. VDBObject maps directly to that schema and additionally
// provides direct access to data via `openvdb::GridBase::Ptr`, making it
// suitable for use in live volume generation and processing. We take
// advantage of this in Gaffer by providing various nodes for manipulating
// volumes.


// Reading
// =======

namespace
{

IECore::ObjectPtr readVolume( pxr::UsdVolVolume &volume, pxr::UsdTimeCode time, const Canceller *canceller )
{
	IECoreVDB::VDBObjectPtr result;
	for( const auto &[fieldName, fieldPath] : volume.GetFieldPaths() )
	{
		UsdVolOpenVDBAsset fieldAsset( volume.GetPrim().GetPrimAtPath( fieldPath ) );
		if( !fieldAsset )
		{
			IECore::msg(
				IECore::Msg::Warning, "IECoreVDB::VolumeAlgo::readVolume",
				"Ignoring \"" + fieldPath.GetAsString() + "\" because it is not an OpenVDBAsset"
			);
			continue;
		}

		std::string fieldFileName;
		if( auto fieldFileNameData = runTimeCast<const StringData>( DataAlgo::fromUSD( fieldAsset.GetFilePathAttr(), time ) ) )
		{
			fieldFileName = fieldFileNameData->readable();
		}
		InternedString gridName;
		if( auto gridNameData = runTimeCast<const InternedStringData>( DataAlgo::fromUSD( fieldAsset.GetFieldNameAttr(), time ) ) )
		{
			gridName = gridNameData->readable();
		}

		std::optional<int> index;
		if( auto indexData = runTimeCast<const IntData>( DataAlgo::fromUSD( fieldAsset.GetFieldIndexAttr(), time ) ) )
		{
			index = indexData->readable();
		}

		if( !fieldFileName.empty() && !gridName.string().empty() )
		{
			if( !result )
			{
				result = new IECoreVDB::VDBObject();
			}
			result->insertField( fieldFileName, fieldName, gridName, index );
		}
	}

	return result;
}

bool volumeMightBeTimeVarying( pxr::UsdVolVolume &volume )
{
	for( const auto &[fieldName, fieldPath] : volume.GetFieldPaths() )
	{
		UsdVolOpenVDBAsset fieldAsset( volume.GetPrim().GetPrimAtPath( fieldPath ) );
		if( !fieldAsset )
		{
			continue;
		}

		if( fieldAsset.GetFilePathAttr().ValueMightBeTimeVarying() )
		{
			return true;
		}
	}
	return false;
}

ObjectAlgo::ReaderDescription<pxr::UsdVolVolume> g_volumeReaderDescription( pxr::TfToken( "Volume" ), readVolume, volumeMightBeTimeVarying );

} // namespace

//////////////////////////////////////////////////////////////////////////
// Writing
//////////////////////////////////////////////////////////////////////////

namespace
{

pxr::TfToken gridClass( const openvdb::GridBase *grid )
{
	switch( grid->getGridClass() )
	{
		case openvdb::GRID_LEVEL_SET :
			return pxr::TfToken( "GRID_LEVEL_SET" );
		case openvdb::GRID_FOG_VOLUME :
			return pxr::TfToken( "GRID_FOG_VOLUME" );
		case openvdb::GRID_STAGGERED :
			return pxr::TfToken( "GRID_STAGGERED" );
		default :
			return pxr::TfToken( "GRID_UNKNOWN" );
	}
}

bool writeVolume( const IECoreVDB::VDBObject *object, const pxr::UsdStagePtr &stage, const pxr::SdfPath &path, pxr::UsdTimeCode time )
{
	auto volume = UsdVolVolume::Define( stage, path );

	for( const auto &fieldName : object->fieldNames() )
	{
		IECoreVDB::VDBObject::ConstFieldPtr field = object->readableField( fieldName );
		assert( field );

		const TfToken fieldNameToken( fieldName );
		auto fieldPath = path.AppendChild( fieldNameToken );
		auto fieldAsset = UsdVolOpenVDBAsset::Define( stage, fieldPath );
		fieldAsset.CreateFilePathAttr().Set( SdfAssetPath( field->fileName() ), time );

		openvdb::GridBase::ConstPtr grid = field->grid();
		assert( grid );

		fieldAsset.CreateFieldNameAttr().Set( TfToken( grid->getName() ) );
		fieldAsset.CreateFieldClassAttr().Set( gridClass( grid.get() ) );

		IECoreVDB::VDBObject::Index index = field->index();
		if( index )
		{
			fieldAsset.CreateFieldIndexAttr().Set( index.value() );
		}

		volume.CreateFieldRelationship( fieldNameToken, fieldPath );
	}

	return true;
}

ObjectAlgo::WriterDescription<IECoreVDB::VDBObject> g_volumeWriterDescription( writeVolume );

} // namespace
