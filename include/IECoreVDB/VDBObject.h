//////////////////////////////////////////////////////////////////////////
//
//  Copyright (c) 2017, John Haddon. All rights reserved.
//
//  Redistribution and use in source and binary forms, with or without
//  modification, are permitted provided that the following conditions are
//  met:
//
//      * Redistributions of source code must retain the above
//        copyright notice, this list of conditions and the following
//        disclaimer.
//
//      * Redistributions in binary form must reproduce the above
//        copyright notice, this list of conditions and the following
//        disclaimer in the documentation and/or other materials provided with
//        the distribution.
//
//      * Neither the name of John Haddon nor the names of
//        any other contributors to this software may be used to endorse or
//        promote products derived from this software without specific prior
//        written permission.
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

#ifndef IECOREVDB_VDBOBJECT_H
#define IECOREVDB_VDBOBJECT_H

#include "IECoreVDB/Export.h"
#include "IECoreVDB/TypeIds.h"

#include "IECoreScene/VisibleRenderable.h"

#include "IECore/CompoundObject.h"
#include "IECore/Export.h"
#include "IECore/Object.h"
#include "IECore/VectorTypedData.h"

#include "openvdb/openvdb.h"

IECORE_PUSH_DEFAULT_VISIBILITY
#include "Imath/ImathBox.h"
IECORE_POP_DEFAULT_VISIBILITY

#include "tbb/spin_rw_mutex.h"

#include <map>
#include <mutex>
#include <optional>
#include <shared_mutex>

namespace IECoreVDB
{

IE_CORE_FORWARDDECLARE( VDBObject );

class IECOREVDB_API VDBObject : public IECoreScene::VisibleRenderable
{

	public :

		// VDB allows multiple grids with the same name in a single file. If a grid name
		// is unique, it is addressed by methods such as `readGrid()` only by name.
		// If a grid name is not unique, a suffix `[N]` is appended to the name for
		// the purpose of reading data. Addressing a uniquely named grid using `[0]` does
		// not work, which is why the index needs to be optional.
		using Index = std::optional<int>;

		struct IECOREVDB_API Field : public IECore::RefCounted
		{
			// We keep the constructor private so it can only be constructed by a VDBObject.
			// This allow us to ensure that the locked file pointer is shared correctly.

			IE_CORE_DECLAREMEMBERPTR( Field );

			~Field() override;

			// Returns the path to the file the field is sourced from or empty string
			// if the grid data has been modified since loading.
			std::string fileName() const;
			// Returns the hash of the field, including all grid leaf data.
			IECore::MurmurHash hash() const;
			// Returns a read-only pointer to the grid data.
			openvdb::GridBase::ConstPtr grid() const;
			// Returns a writable pointer to the grid data.
			openvdb::GridBase::Ptr grid();
			// Returns the unique grid name used to address the grid data, including
			// index suffix if any.
			std::string uniqueGridName() const;
			// Returns the bound of the grid data.
			Imath::Box3f bound() const;
			// Returns the index of the field into the list of fields from the source VDB
			// file with identical grid names.
			Index index() const;

			private:

				friend class VDBObject;

				// Grid instances can share node tree data with other instances. Reading the
				// grid's node tree must be done while holding `LockedFile::mutex`.
				struct LockedFile
				{
					LockedFile( openvdb::io::File* file ) : file( file )
					{}

					std::unique_ptr<openvdb::io::File> file;
					std::recursive_mutex mutex;
				};

				Field( openvdb::GridBase::Ptr grid, std::shared_ptr<LockedFile> file, const Index index );
				Field( openvdb::GridBase::Ptr grid );

				void readGridContents() const;

				mutable openvdb::GridBase::Ptr m_grid;
				mutable std::shared_ptr<LockedFile> m_lockedFile;
				const Index m_index;

				mutable IECore::MurmurHash m_hash;
				mutable bool m_hashValid;

				mutable std::once_flag m_readGridFlag;

				/// \todo When we are clear to use c++20, can most (all?) uses
				/// of this mutex be replaced with `std::atomic<shared_ptr>`?
				using GridMutex = tbb::spin_rw_mutex;
				mutable GridMutex m_gridMutex;

				using HashMutex = std::shared_mutex;
				mutable HashMutex m_hashMutex;
		};

		IE_CORE_DECLAREPTR( Field );

		// Constructs an empty `VDBObject` that can be populated with fields using `insertField()`.
		VDBObject();

		IE_CORE_DECLAREEXTENSIONOBJECT( IECoreVDB::VDBObject, VDBObjectTypeId, IECoreScene::VisibleRenderable );

		// Returns a VDBObject populated with one field per grid. If multiple grids have the same name,
		// only the first is loaded and a warning is emitted.
		static VDBObjectPtr load( const std::string &fileName );
		// Returns a list of VDBObject to represent all grids contained in the given file. If multiple grids
		// have the same name, each VDBObject will hold fields with the same grid index. The index into the
		// returned vector matches the grid index.
		static std::vector<VDBObjectPtr> loadAll( const std::string &fileName );

		// Inserts a field from a VDB file. Must not be called concurrently with anything else.
		void insertField( const std::string &fileName, const std::string &fieldName, const std::string &gridName, const Index index );
		// Inserts a field from VDB data. Must not be called concurrently with anything else.
		void insertField( const std::string &fieldName, openvdb::GridBase::Ptr grid );
		// Removes a field. Must not be called concurrently with anything else.
		void removeField( const std::string &name );

		// Returns a read-only pointer to the field. Reads the grid data for the field if it
		// has not already been loaded.
		ConstFieldPtr readableField( const std::string &fieldName ) const;
		// Returns a writable pointer to the field. Reads the grid data for the field if it
		// has not already been loaded. The field and grid data will be copies if either is
		// already held by a previous call to `readableField()` or `writableField()`.
		FieldPtr writableField( const std::string &fieldName );

		// Returns the names of all fields.
		std::vector<std::string> fieldNames() const;

		// Returns the bound of all fields.
		Imath::Box3f bound() const override;

		// Returns the path to the VDB file holding all of the fields. Returns empty string
		// if any field's grid data has been modified or if fields are sourced from multiple files.
		// Note that if this returns non-empty, it means that all of the fields are contained
		// within the file, but not necessarily that all of the file's grids are contained
		// in this object.
		std::string fileName() const;

	protected :

		virtual ~VDBObject();

	private :

		void insertField( const std::string &fieldName, FieldPtr field );

		static const unsigned int m_ioVersion;

		std::map<std::string, FieldPtr> m_fields;

};

} // namespace IECoreVDB

#endif // IECOREVDB_VDBOBJECT_H
