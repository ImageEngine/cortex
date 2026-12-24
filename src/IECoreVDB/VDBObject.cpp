//////////////////////////////////////////////////////////////////////////
//
//  Copyright (c) 2017, John Haddon. All rights reserved.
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

#include "IECoreVDB/VDBObject.h"

#include "IECore/Exception.h"
#include "IECore/MessageHandler.h"
#include "IECore/MurmurHash.h"
#include "IECore/SimpleTypedData.h"

#include "openvdb/io/Stream.h"
#include "openvdb/openvdb.h"

#include "boost/iostreams/categories.hpp"
#include "boost/iostreams/stream.hpp"

#include <algorithm>
#include <filesystem>
#include <numeric>
#include <unordered_set>

using namespace IECore;
using namespace IECoreVDB;

namespace
{

//! Calculate the worldspace bounds - 0.5 padding required to include the full volume and not the bound of the voxel centres.
template<typename T>
Imath::Box<Imath::Vec3<T> > worldBound( const openvdb::GridBase *grid, float padding = 0.50f )
{
	openvdb::CoordBBox vdbBbox;
	try
	{
		vdbBbox.min() = openvdb::Coord( grid->metaValue<openvdb::Vec3i>( grid->META_FILE_BBOX_MIN ) );
		vdbBbox.max() = openvdb::Coord( grid->metaValue<openvdb::Vec3i>( grid->META_FILE_BBOX_MAX ) );
	}
	catch( ... )
	{
		// If we don't have metadata available, then hopefully it's because the vdb was freshly created and
		// hasn't been saved to file yet, which should mean it's fully loaded, and we can call
		// evalActiveVoxelBoundingBox.
		// \todo : Can we guarantee that every VDB either is loaded, or has metadata?
		vdbBbox = grid->evalActiveVoxelBoundingBox();
	}

	openvdb::Vec3d offset = openvdb::Vec3d( padding );
	openvdb::BBoxd indexBounds = openvdb::BBoxd( vdbBbox.min() - offset, vdbBbox.max() + offset );
	openvdb::BBoxd worldBounds = grid->transform().indexToWorld( indexBounds );
	openvdb::Vec3d minBB = worldBounds.min();
	openvdb::Vec3d maxBB = worldBounds.max();

	return Imath::Box<Imath::Vec3<T> >( Imath::Vec3<T>( minBB[0], minBB[1], minBB[2] ), Imath::Vec3<T>( maxBB[0], maxBB[1], maxBB[2] ) );
}


//! allow hashing via a io stream interface.
struct MurmurHashSink
{
	typedef char char_type;
	typedef boost::iostreams::sink_tag category;

	MurmurHashSink(MurmurHash &hash)
	: hash(hash)
	{
	}

	std::streamsize write( const char *s, std::streamsize n )
	{
		hash.append( s, n );
		return n;
	}

	MurmurHash &hash;
};

const bool g_initialised = [] () {

	openvdb::initialize();

	/// \todo Remove when we upgrade to OpenVDB 13.
	using HalfTree = openvdb::tree::Tree4<openvdb::math::half, 5, 4, 3>::Type;
	using HalfGrid = openvdb::Grid<HalfTree>;
	if( !HalfGrid::isRegistered() )
	{
		HalfGrid::registerGrid();
	}

	return true;

} ();

std::pair<std::string, VDBObject::Index> parseGridName( const std::string &gridName )
{
	VDBObject::Index index;

	if( gridName.back() != ']' )
	{
		return { gridName, index };
	}

	const size_t bracketPosition = gridName.find( '[' );

	const std::string fieldName = gridName.substr( 0, bracketPosition );

	try
	{
		index = bracketPosition != std::string::npos ? std::stoi( gridName.substr( bracketPosition + 1 ) ) : VDBObject::Index();
	}
	catch( std::exception & )
	{
		return { gridName, index };
	}

	return { fieldName, index };
}

}  // namespace

IE_CORE_DEFINEOBJECTTYPEDESCRIPTION( VDBObject );

const unsigned int VDBObject::m_ioVersion = 0;

VDBObject::VDBObject()
{
}

VDBObject::~VDBObject()
{
}

VDBObjectPtr VDBObject::load( const std::string &fileName )
{
	VDBObjectPtr result = new VDBObject();

	auto vdbFile = std::make_unique<openvdb::io::File>( fileName );
	vdbFile->open();

	std::unordered_set<std::string> visited;

	for( auto it = vdbFile->beginName(), eIt = vdbFile->endName(); it != eIt; ++it )
	{
		const auto &[fieldName, index] = parseGridName( it.gridName() );

		if( visited.find( fieldName ) != visited.end() )
		{
			msg(
				Msg::Level::Warning,
				"VDBOBject::load()",
				fmt::format(
					"OpenVDB file \"{}\" contains multiple grids named \"{}\". Only the first will be loaded.",
					fileName,
					fieldName
				)
			);
			continue;
		}

		result->insertField( fileName, fieldName, fieldName, index );
		visited.insert( fieldName );
	}

	return result;
}

std::vector<VDBObjectPtr> VDBObject::loadAll( const std::string &fileName )
{
	std::map<int, VDBObjectPtr> gridMap;

	auto vdbFile = std::make_unique<openvdb::io::File>( fileName );
	vdbFile->open();

	for( auto it = vdbFile->beginName(), eIt = vdbFile->endName(); it != eIt; ++it )
	{
		const auto &[fieldName, index] = parseGridName( it.gridName() );

		int mapIndex = index.value_or( 0 );
		auto mapIt = gridMap.find( mapIndex );
		if( mapIt == gridMap.end() )
		{
			VDBObjectPtr o = new VDBObject();
			o->insertField( fileName, fieldName, fieldName, index );
			gridMap.insert( { mapIndex, std::move( o ) } );
			continue;
		}
		mapIt->second->insertField( fileName, fieldName, fieldName, index );
	}

	std::vector<VDBObjectPtr> result;
	result.reserve( gridMap.size() );
	for( auto &[index, vdbObject] : gridMap )
	{
		result.push_back( std::move( vdbObject ) );
	}

	return result;
}

void VDBObject::insertField( const std::string &fileName, const std::string &fieldName, const std::string &gridName, const Index index )
{
	const std::string genericFileName = std::filesystem::path( fileName ).generic_string();
	std::shared_ptr<Field::LockedFile> lockedFile;
	for( const auto &[name, field] : m_fields )
	{
		if( field->fileName() == genericFileName )
		{
			lockedFile = field->m_lockedFile;
			break;
		}
	}

	if( !lockedFile )
	{
		lockedFile = std::make_shared<Field::LockedFile>( new openvdb::io::File( fileName ) );
		// prevents a local tmp copy of the VDB for all file sizes
		// if this is not set then small VDB files are copied locally before reading
		lockedFile->file->setCopyMaxBytes( 0 );
		//lazy loading of grid data is default enabling OPENVDB_DISABLE_DELAYED_LOAD will load the grids up front
		lockedFile->file->open();
	}

	Index checkedIndex = index;
	openvdb::GridBase::Ptr grid;
	{
		std::scoped_lock<std::recursive_mutex> lock( lockedFile->mutex );
		// Some DCCs always output the grid index, even if the grid name is unique.
		// Getting grid data from OpenVDB will error in that case, so we
		// remove the index if it is not applicable.
		/// \todo Does this belong in IECoreUSD? That would require that module to be
		/// dependent on OpenVDB, which it currently isn't.
		if( index && index.value() == 0 )
		{
			const openvdb::GridPtrVecPtr allGridMeta = lockedFile->file->readAllGridMetadata();

			const int gridNameCount = std::accumulate(
				allGridMeta->cbegin(),
				allGridMeta->cend(),
				0,
				[&gridName]( int a, const openvdb::GridBase::Ptr &b )
				{
					return a + ( b->getName() == gridName );
				}
			);
			if( gridNameCount < 2 )
			{
				checkedIndex = std::nullopt;
			}
		}

		const std::string uniqueName = gridName + ( checkedIndex ? ( "[" + std::to_string( checkedIndex.value() ) + "]" ) : "" );
		grid = lockedFile->file->readGridMetadata( uniqueName );
	}
	insertField( fieldName, new Field( grid, lockedFile, checkedIndex ) );
}

void VDBObject::insertField( const std::string &fieldName, openvdb::GridBase::Ptr grid )
{
	VDBObject::FieldPtr field = new Field( grid );
	insertField( fieldName, field );
}

void VDBObject::insertField( const std::string &fieldName, FieldPtr field )
{
	auto [it, inserted] = m_fields.insert( { fieldName, field } );
	if( !inserted )
	{
		it->second = field;
	}
}

void VDBObject::removeField( const std::string &fieldName )
{
	auto it = m_fields.find( fieldName );

	if ( it != m_fields.end() )
	{
		m_fields.erase( it );
	}
}

VDBObject::ConstFieldPtr VDBObject::readableField( const std::string &fieldName ) const
{
	auto it = m_fields.find( fieldName );
	if ( it == m_fields.end() )
	{
		return nullptr;
	}

	it->second->readGridContents();

	return it->second;
}

VDBObject::FieldPtr VDBObject::writableField( const std::string &fieldName )
{
	auto it = m_fields.find( fieldName );
	if ( it == m_fields.end() )
	{
		return nullptr;
	}

	it->second->readGridContents();

	{
		// Make sure we keep the field and its mutex alive until the lock is released.
		FieldPtr field = it->second;
		Field::GridMutex::scoped_lock lock( field->m_gridMutex, true );

		if( field->refCount() > 2 )  // Using 2 accounts for `it->second` and `field`
		{
			it->second = new Field( field->m_grid->deepCopyGrid(), nullptr, field->index() );
		}
		else if( field->m_grid.use_count() > 1 )
		{
			it->second->m_grid = field->m_grid->deepCopyGrid();
		}
	}

	it->second->m_lockedFile.reset();

	std::unique_lock<Field::HashMutex> lock( it->second->m_hashMutex );
	it->second->m_hashValid = false;

	return it->second;
}

std::vector<std::string> VDBObject::fieldNames() const
{
	std::vector<std::string> outputFieldNames;
	outputFieldNames.reserve( m_fields.size() );
	for( const auto &it : m_fields )
	{
		outputFieldNames.push_back( it.first );
	}
	return outputFieldNames;
}

Imath::Box3f VDBObject::bound() const
{
	Imath::Box3f combinedBounds;

	for( const auto &[name, field] : m_fields )
	{
		combinedBounds.extendBy( field->bound() );
	}

	return combinedBounds;
}

std::string VDBObject::fileName() const
{
	std::string commonFileName;
	for( const auto &[name, field] : m_fields )
	{
		if( field->fileName().empty() )
		{
			return std::string();
		}

		if( commonFileName.empty() )
		{
			commonFileName = field->fileName();
			continue;
		}

		if( commonFileName != field->fileName() )
		{
			return std::string();
		}
	}
	return commonFileName;
}

bool VDBObject::isEqualTo( const IECore::Object *other ) const
{
	if( !IECoreScene::VisibleRenderable::isEqualTo( other ) )
	{
		return false;
	}

	const VDBObject *vdbObject = runTimeCast<const VDBObject>( other );

	if( !vdbObject )
	{
		return false;
	}

	if ( m_fields.size() != vdbObject->m_fields.size() )
	{
		return false;
	}

	for ( const auto &[name, field] : m_fields )
	{
		const auto itOther = vdbObject->m_fields.find( name );
		if ( itOther == vdbObject->m_fields.end() )
		{
			return false;
		}

		if (itOther->second->hash() != field->hash())
		{
			return false;
		}
	}

	return true;
}

void VDBObject::hash( IECore::MurmurHash &h ) const
{
	IECoreScene::VisibleRenderable::hash( h );

	for( const auto &[name, field] : m_fields )
	{
		h.append( name );
		h.append( field->hash() );
	}
}

void VDBObject::copyFrom( const IECore::Object *other, IECore::Object::CopyContext *context )
{
	IECoreScene::VisibleRenderable::copyFrom( other, context );

	const VDBObject *vdbObject = runTimeCast<const VDBObject>( other );

	if( !vdbObject )
	{
		return;
	}

	m_fields = vdbObject->m_fields;
}

void VDBObject::save( IECore::Object::SaveContext *context ) const
{
	IECoreScene::VisibleRenderable::save( context );
	throw IECore::NotImplementedException( "VDBObject::save" );
}

void VDBObject::load( IECore::Object::LoadContextPtr context )
{
	IECoreScene::VisibleRenderable::load( context );
	throw IECore::NotImplementedException( "VDBObject::load" );
}

void VDBObject::memoryUsage( IECore::Object::MemoryAccumulator &acc ) const
{
	IECoreScene::VisibleRenderable::memoryUsage( acc );

	for( const auto &[fieldName, field] : m_fields )
	{
		openvdb::GridBase::Ptr grid;
		{
			Field::GridMutex::scoped_lock lock( field->m_gridMutex, false );
			grid = field->m_grid;
		}
		acc.accumulate( grid.get(), grid->memUsage() );
	}
}

///////////////////////////////////////////////////////////////////////////////
// VDBObject::Field
///////////////////////////////////////////////////////////////////////////////

VDBObject::Field::Field( openvdb::GridBase::Ptr grid, std::shared_ptr<LockedFile> file, const VDBObject::Index index ) :
	m_grid( grid ), m_lockedFile( file ), m_index( index ), m_hash(), m_hashValid( false )
{
}

VDBObject::Field::Field( openvdb::GridBase::Ptr grid ) :
	m_grid( grid ), m_lockedFile(), m_index(), m_hash(), m_hashValid( false )
{
}

VDBObject::Field::~Field()
{

}

openvdb::GridBase::ConstPtr VDBObject::Field::grid() const
{
	GridMutex::scoped_lock lock( m_gridMutex, false );
	return m_grid;
}

openvdb::GridBase::Ptr VDBObject::Field::grid()
{
	GridMutex::scoped_lock lock( m_gridMutex, false );
	return m_grid;
}

std::string VDBObject::Field::fileName() const
{
	if( m_lockedFile )
	{
		return std::filesystem::path( m_lockedFile->file->filename() ).generic_string();
	}
	return std::string();
}

MurmurHash VDBObject::Field::hash() const
{
	{
		std::shared_lock<HashMutex> hashLock( m_hashMutex );
		if( m_hashValid )
		{
			return m_hash;
		}
	}

	std::unique_lock<HashMutex> hashLock( m_hashMutex );
	if( m_hashValid )
	{
		// Another thread has done the work.
		return m_hash;
	}

	openvdb::GridBase::Ptr grid;
	{
		GridMutex::scoped_lock gridMutex( m_gridMutex, false );
		grid = m_grid;
	}

	IECore::MurmurHash h;

	MurmurHashSink sink( h );
	boost::iostreams::stream<MurmurHashSink> hashStream( sink );

	openvdb::io::StreamMetadata::Ptr streamMetadata ( new openvdb::io::StreamMetadata() );
	openvdb::io::setStreamMetadataPtr( hashStream, streamMetadata );

	grid->writeMeta( hashStream );
	grid->writeTopology( hashStream );
	grid->writeBuffers( hashStream );
	grid->writeTransform( hashStream );
	hashStream.flush();

	if( m_index )
	{
		h.append( m_index.value() );
	}
	if( m_lockedFile )
	{
		h.append( m_lockedFile->file->filename() );
	}

	{
		GridMutex::scoped_lock gridLock( m_gridMutex, false );
		if( grid == m_grid )
		{
			// We have in fact hashed the current grid, store the result.
			m_hash = h;
			m_hashValid = true;
		}
	}

	// Return the result of hash computation for the grid we started with, which
	// may or may not be the current grid.
	return h;
}

std::string VDBObject::Field::uniqueGridName() const
{
	GridMutex::scoped_lock lock( m_gridMutex, false );
	return m_grid->getName() + ( m_index ? ( "[" + std::to_string( m_index.value() ) + "]" ) : "" );
}

Imath::Box3f VDBObject::Field::bound() const
{
	GridMutex::scoped_lock lock( m_gridMutex, false );
	return worldBound<float>( m_grid.get() );
}

VDBObject::Index VDBObject::Field::index() const
{
	return m_index;
}

void VDBObject::Field::readGridContents() const
{
	std::call_once(
		m_readGridFlag,
		[this]()
		{
			if( m_lockedFile && m_lockedFile->file )
			{
				const std::string gridName = uniqueGridName();
				{
					openvdb::GridBase::Ptr resultGrid;
					{
						std::scoped_lock<std::recursive_mutex> lock( m_lockedFile->mutex );
						resultGrid = m_lockedFile->file->readGrid( gridName );
					}
					std::unique_lock<HashMutex> hashLock( m_hashMutex );
					GridMutex::scoped_lock gridLock( m_gridMutex, true );
					m_grid = resultGrid;
					m_hashValid = false;
				}
			}
		}
	);
}
