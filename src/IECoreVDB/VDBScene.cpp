//////////////////////////////////////////////////////////////////////////
//
//  Copyright (c) 2017, Image Engine Design. All rights reserved.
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


#include "IECoreVDB/TypeIds.h"
#include "IECoreVDB/VDBObject.h"

#include "IECoreScene/SceneInterface.h"

#include "IECore/MessageHandler.h"
#include "IECore/SimpleTypedData.h"

#include "openvdb/openvdb.h"

#include "boost/algorithm/string/predicate.hpp"

#include <filesystem>
#include <optional>

using namespace Imath;
using namespace IECore;
using namespace IECoreScene;
using namespace IECoreVDB;

using namespace openvdb;
namespace
{

const SceneInterface::Name g_objectName("vdb");

SceneInterface::Name nameFromIndex( const VDBObject::Index index )
{
	return InternedString( g_objectName.string() + ( index ? ( index.value() > 0 ? std::to_string( index.value() ) : "" ) : "" ) );
}

std::vector<VDBObjectPtr> loadAllWithDefaultObject( const std::string &fileName )
{
	std::vector<VDBObjectPtr> objects = VDBObject::loadAll( fileName );
	if( !objects.empty() )
	{
		return objects;
	}

	return { new VDBObject() };
}

// Returns `true` and stores the index in `index` if a valid index is found. Otherwise returns `false`.
bool indexFromName( const SceneInterface::Name &name, const int numChildNames, VDBObject::Index &index )
{
	if( name == g_objectName )
	{
		index = numChildNames > 1 ? 0 : VDBObject::Index();
		return true;
	}

	if( !boost::algorithm::starts_with( name.string(), g_objectName.string() ) )
	{
		return false;
	}

	try
	{
		const int i = std::stoi( name.c_str() + 3 );
		if( i >= 0 && i < numChildNames )
		{
			index = i;
			return true;
		}
		return false;
	}
	catch(const std::exception & )
	{
		return false;
	}
}

class VDBScene : public SceneInterface
{

	public :

		IE_CORE_DECLARERUNTIMETYPEDEXTENSION( VDBScene, VDBSceneTypeId, IECoreScene::SceneInterface );

		VDBScene( const std::string &fileName, IndexedIO::OpenMode openMode )
		: SceneInterface(),
			m_rootData( new RootData(fileName) ),
			m_index( std::nullopt )
		{
		}

		~VDBScene() override
		{
		}

		std::string fileName() const override
		{
			return rootData().m_fileName;
		}

		Name name() const override
		{
			if ( m_parent )
			{
				return nameFromIndex( m_index );
			}
			else
			{
				return Name();
			}

		}

		void path( Path &p ) const override
		{

			if ( m_parent )
			{
				p = { nameFromIndex( m_index ) };
			}
			else
			{
				p.clear();
			}
		}

		////////////////////////////////////////////////////
		// Bounds
		////////////////////////////////////////////////////

		Imath::Box3d readBound( double time ) const override
		{
			Imath::Box3d result;
			if( m_parent )
			{
				const Imath::Box3f bound = m_parent->m_rootData->m_vdbObjects[m_index.value_or( 0 )]->bound();
				result = Imath::Box3d(bound.min, bound.max);
			}
			else
			{
				for( const auto &v : m_rootData->m_vdbObjects )
				{
					Imath::Box3f vBound = v->bound();
					result.extendBy( Imath::Box3d( vBound.min, vBound.max ) );
				}
			}

			return result;
		}

		 void writeBound( const Imath::Box3d &bound, double time ) override
		 {
			 throw IECore::NotImplementedException("");
		 }

		////////////////////////////////////////////////////
		// Transforms
		////////////////////////////////////////////////////

		ConstDataPtr readTransform( double time ) const override
		{
			return new M44dData;
		}

		Imath::M44d readTransformAsMatrix( double time ) const override
		{
			return M44d();
		}

		void writeTransform( const Data *transform, double time ) override
		{
			throw IECore::NotImplementedException("");
		}

		////////////////////////////////////////////////////
		// Attributes
		////////////////////////////////////////////////////

		bool hasAttribute( const Name &name ) const override
		{
			return false;
		}

		/// Fills attrs with the names of all attributes available in the current directory
		void attributeNames( NameList &attrs ) const override
		{
			attrs = {};
		}

		ConstObjectPtr readAttribute( const Name &name, double time ) const override
		{
			return nullptr;
		}

		void writeAttribute( const Name &name, const Object *attribute, double time ) override
		{
			throw IECore::NotImplementedException("");
		}

		////////////////////////////////////////////////////
		// Tags
		////////////////////////////////////////////////////

		bool hasTag( const Name &name, int filter = LocalTag ) const override
		{
			return false;
		}

		void readTags( NameList &tags, int filter = LocalTag ) const override
		{
			tags = {};
		}

		void writeTags( const NameList &tags ) override
		{
			throw IECore::NotImplementedException("");
		}


		////////////////////////////////////////////////////
		// Sets
		////////////////////////////////////////////////////

		NameList setNames( bool includeDescendantSets = true ) const override
		{
			return NameList();
		}

		IECore::PathMatcher readSet( const Name &name, bool includeDescendantSets = true, const Canceller *canceller = nullptr ) const override
		{
			return PathMatcher();
		}

		void writeSet( const Name &name, const IECore::PathMatcher &set ) override
		{
			throw IECore::NotImplementedException( "VDBScene::writeSet() Not supported" );
		}

		void hashSet( const Name &setName, IECore::MurmurHash &h ) const override
		{
			SceneInterface::hashSet( setName, h );
		}

		////////////////////////////////////////////////////
		// Objects
		////////////////////////////////////////////////////

		bool hasObject() const override
		{
			return true;
		}

		ConstObjectPtr readObject( double time, const Canceller *canceller = nullptr ) const override
		{
			if ( m_parent )
			{
				return m_parent->m_rootData->m_vdbObjects[m_index.value_or( 0 )];
			}
			else
			{
				return nullptr;
			}

		}

		PrimitiveVariableMap readObjectPrimitiveVariables( const std::vector<InternedString> &primVarNames, double time ) const override
		{
			return PrimitiveVariableMap();
		}

		void writeObject( const Object *object, double time ) override
		{
			throw IECore::NotImplementedException("");
		}

		////////////////////////////////////////////////////
		// Hierarchy
		////////////////////////////////////////////////////

		/// Convenience method to determine if a child exists
		bool hasChild( const Name &name ) const override
		{
			if ( !m_parent )
			{
				VDBObject::Index index;
				return indexFromName( name, m_rootData->m_vdbObjects.size(), index );
			}

			return false;
		}
		/// Queries the names of any existing children of path() within
		/// the scene.
		void childNames( NameList &childNames ) const override
		{
			if ( m_parent )
			{
				childNames = NameList();
			}
			else
			{
				childNames = { g_objectName };
				for( size_t i = 1; i < rootData().m_vdbObjects.size(); ++i )
				{
					childNames.push_back( nameFromIndex( i ) );
				}
			}

		}
		/// Returns an object for the specified child location in the scene.
		/// If the child does not exist then it will behave according to the
		/// missingBehavior parameter. May throw and exception, may return a NULL pointer,
		/// or may create the child (if that is possible).
		/// Bounding boxes will be automatically propagated up from the children
		/// to the parent as it is written.
		SceneInterfacePtr child( const Name &name, MissingBehaviour missingBehaviour = ThrowIfMissing ) override
		{
			VDBScene::Ptr result;
			if ( !m_parent )
			{
				VDBObject::Index index;
				if( indexFromName( name, m_rootData->m_vdbObjects.size(), index ) )
				{
					result = new VDBScene( this, index );
				}
			}

			if ( !result && missingBehaviour == ThrowIfMissing )
			{
				throw IECore::InvalidArgumentException("VDBSCene::child(): no child called " + name.string());
			}
			if ( !result && missingBehaviour == CreateIfMissing )
			{
				throw IECore::InvalidArgumentException("VDBScene::child(): CreateIfMissing not supported");
			}

			return result;
		}

		/// Returns a read-only interface for a child location in the scene.
		ConstSceneInterfacePtr child( const Name &name, MissingBehaviour missingBehaviour = ThrowIfMissing ) const override
		{
			return const_cast< VDBScene* >( this )->child( name, missingBehaviour );
		}

		/// Returns a writable interface to a new child. Throws an exception if it already exists.
		/// Bounding boxes will be automatically propagated up from the children
		/// to the parent as it is written.
		SceneInterfacePtr createChild( const Name &name ) override
		{
			throw IECore::NotImplementedException("");
		}

		/// Returns a interface for querying the scene at the given path (full path).
		SceneInterfacePtr scene( const Path &path, MissingBehaviour missingBehaviour = ThrowIfMissing ) override
		{
			if ( path.empty() )
			{
				return m_parent ? m_parent : this;
			}

			VDBScene::Ptr result;
			if ( path.size() == 1 )
			{
				VDBObject::Index index;
				VDBScene::Ptr root = m_parent ? m_parent : this;
				if( indexFromName( path[0], root->m_rootData->m_vdbObjects.size(), index ) )
				{
					result = new VDBScene( root, index );
				}
			}

			if ( !result && missingBehaviour == ThrowIfMissing)
			{
				std::string pathStr;
				IECoreScene::SceneInterface::pathToString(path, pathStr);
				bool isRoot = (m_parent != nullptr);
				if ( isRoot )
				{
					throw IECore::InvalidArgumentException("VDBSCene::scene(): no path called '" + pathStr + "' is root!" );
				}
				else
				{
					throw IECore::InvalidArgumentException("VDBSCene::scene(): no path called '" + pathStr + "'");
				}

			}
			else if ( !result && missingBehaviour == CreateIfMissing )
			{
				throw IECore::NotImplementedException("VDBScene::scene(): CreateIfMissing not supported");
			}
			return result;
		}

		/// Returns a const interface for querying the scene at the given path (full path).
		ConstSceneInterfacePtr scene( const Path &path, MissingBehaviour missingBehaviour = ThrowIfMissing ) const override
		{
			return const_cast< VDBScene* >( this )->scene( path, missingBehaviour );
		}

		////////////////////////////////////////////////////
		// Hash
		////////////////////////////////////////////////////

		void hash( HashType hashType, double time, MurmurHash &h ) const override
		{
			// todo split this into multiple functions once SceneInterface API
			// has been updated to have separate hash functions for each HashType
			SceneInterface::hash (hashType, time, h);
			h.append( hashType );

			if ( hashType == ChildNamesHash )
			{
				h.append( m_parent == nullptr );
			}
			else if ( hashType == ObjectHash )
			{
				h.append( m_parent == nullptr );

				if ( m_parent )
				{
					h.append( rootData().m_fileName );
					if( m_index )
					{
						h.append( m_index.value() );
					}
				}
			}
			else if ( hashType == BoundHash )
			{
				h.append( rootData().m_fileName );
				if( m_index )
				{
					h.append( m_index.value() );
				}
			}
			else if ( hashType == HierarchyHash )
			{
				h.append( rootData().m_fileName );
				h.append( m_parent == nullptr );
				if( m_index )
				{
					h.append( m_index.value() );
				}
			}
			else if ( hashType == AttributesHash )
			{
				//no attributes on VDB files so pass through
			}

		}

	private :

		VDBScene( VDBScene::Ptr parent, const VDBObject::Index index )
		: m_parent( parent ), m_index( index )
		{
		}

		static FileFormatDescription<VDBScene> g_description;

		struct RootData
		{
			RootData(const std::string& fileName)
			: m_fileName( std::filesystem::path( fileName ).generic_string() ), m_vdbObjects( loadAllWithDefaultObject( fileName ) )
			{
			}

			const std::string m_fileName;
			const std::vector<VDBObjectPtr> m_vdbObjects;
		};

		RootData &rootData() const
		{
			if ( m_parent )
			{
				return m_parent->rootData();
			}
			else
			{
				return *m_rootData;
			}
		}

		const std::shared_ptr<RootData> m_rootData;
		const Ptr m_parent;
		const VDBObject::Index m_index;

};

IE_CORE_DEFINERUNTIMETYPED( VDBScene )

SceneInterface::FileFormatDescription<VDBScene> VDBScene::g_description(".vdb", IndexedIO::Read );

} // namespace
