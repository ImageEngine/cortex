##########################################################################
#
#  Copyright (c) 2017, Image Engine Design Inc. All rights reserved.
#
#  Redistribution and use in source and binary forms, with or without
#  modification, are permitted provided that the following conditions are
#  met:
#
#      * Redistributions of source code must retain the above
#        copyright notice, this list of conditions and the following
#        disclaimer.
#
#      * Redistributions in binary form must reproduce the above
#        copyright notice, this list of conditions and the following
#        disclaimer in the documentation and/or other materials provided with
#        the distribution.
#
#      * Neither the name of Image Engine Design Inc nor the names of
#        any other contributors to this software may be used to endorse or
#        promote products derived from this software without specific prior
#        written permission.
#
#  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS
#  IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
#  THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
#  PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
#  CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
#  EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
#  PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
#  PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
#  LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
#  NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
#  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
#
##########################################################################

import os
import pathlib
import unittest
import imath

import IECore
import IECoreVDB
from VDBTestCase import VDBTestCase

class VDBObjectTest( VDBTestCase ) :

	def setUp( self ) :
		VDBTestCase.setUp( self )

	def testField( self ) :

		sourcePath = self.dataDir / "multiGrid.vdb"
		vdbObjects = IECoreVDB.VDBObject.loadAll( str( sourcePath ) )

		for i, vdbObject in enumerate( vdbObjects ) :
			fieldNames = vdbObject.fieldNames()
			for f in fieldNames :
				field = vdbObject.writableField( f )
				# We can only get writable fields in Python, so file name has been cleared.
				self.assertEqual( field.fileName(), "" )
				self.assertEqual( field.uniqueGridName(), f"{f}[{i}]" )
				self.assertEqual( field.index(), i )

		missingField = vdbObject.writableField( "emptyField" )
		self.assertIsNone( missingField )

	def testNoIndex( self ) :

		sourcePath = self.dataDir / "smoke.vdb"
		vdbObject = IECoreVDB.VDBObject.load( str( sourcePath ) )

		for f in vdbObject.fieldNames() :
			field = vdbObject.writableField( f )
			self.assertIsNone( field.index() )

	def testLoadSingleLocationFromFile( self ) :
		singlePath = self.dataDir / "sphere.vdb"
		with IECore.CapturingMessageHandler() as mh :
			vdbObject = IECoreVDB.VDBObject.load( str( singlePath ) )

		self.assertEqual( len( mh.messages ), 0 )
		self.assertEqual( vdbObject.fileName(), singlePath.as_posix() )

		with IECore.CapturingMessageHandler() as mh :
			vdbObjects = IECoreVDB.VDBObject.loadAll( str( singlePath ) )
		self.assertEqual( len( mh.messages ), 0 )
		self.assertEqual( len( vdbObjects ), 1 )
		self.assertEqual( vdbObjects[0].fileName(), singlePath.as_posix() )

	def testLoadMultipleLocationsFromFile( self ) :

		multiPath = self.dataDir / "multiGrid.vdb"

		with IECore.CapturingMessageHandler() as mh :
			vdbObject = IECoreVDB.VDBObject.load( str( multiPath ) )

		self.assertEqual( len( mh.messages ), 4 )  # One warning per grid
		self.assertRegex( mh.messages[0].message, ".*contains multiple grids.*")

		# with IECore.CapturingMessageHandler() as mh :
		# 	vdbObjects = IECoreVDB.VDBObject.loadAll( str( multiPath ) )
		# self.assertEqual( len( mh.messages ), 0 )
		# self.assertEqual( len( vdbObjects ), 2 )
		# for i in range( 0, len( vdbObjects ) ) :
		# 	self.assertEqual( vdbObjects[i].fileName(), multiPath.as_posix() )

	def testEmptyVDBObject( self ) :
		emptyVDB = IECoreVDB.VDBObject()
		self.assertEqual( emptyVDB.fileName(), "" )
		self.assertEqual( emptyVDB.bound(), imath.Box3f() )
		self.assertEqual( emptyVDB.fieldNames(), [] )

	def testCanEstimateMemoryUsage( self ):

		sourcePath = self.dataDir / "smoke.vdb"
		vdbObject = IECoreVDB.VDBObject.load( str( sourcePath ) )

		# Metadata and transform only
		self.assertTrue( 1000 <= vdbObject.memoryUsage() <= 1500, "actual memory usage: {0}".format( vdbObject.memoryUsage() ) )

		densityField = vdbObject.writableField( "density" )
		self.assertIsNotNone( densityField )
		# We've loaded the voxel tree, but not the leaf data (because we use delayed load).
		self.assertTrue( 787750 <= vdbObject.memoryUsage() <= 788250, "actual memory usage: {0}".format( vdbObject.memoryUsage() ) )

		def incValue( value ):
			return value + 1

		grid = densityField.grid()
		grid.mapAll( incValue )

		# Visiting all of the leaf nodes loads their data.
		self.assertTrue( 7022000 <= vdbObject.memoryUsage() <= 7022300, "actual memory usage: {0}".format( vdbObject.memoryUsage() ) )

	def testCanRemoveField( self ) :
		sourcePath = self.dataDir / "smoke.vdb"

		vdbObject = IECoreVDB.VDBObject.load( str( sourcePath ) )
		self.assertEqual(vdbObject.fieldNames(), ['density'])
		h1 = vdbObject.hash()

		vdbObject.removeField('density')
		self.assertEqual(vdbObject.fieldNames(), [])
		h2 = vdbObject.hash()

		self.assertNotEqual(h1, h2)

		emptyVDBObject = IECoreVDB.VDBObject()
		h3 = emptyVDBObject.hash()
		self.assertEqual(h3, h2)

	def testHashIdenticalForFileLoadedTwice( self ):
		sourcePath = self.dataDir / "smoke.vdb"

		vdbObject1 = IECoreVDB.VDBObject.load( str( sourcePath ) )
		vdbObject2 = IECoreVDB.VDBObject.load( str( sourcePath ) )

		self.assertEqual( vdbObject1.hash(), vdbObject2.hash() )

	def testCopiedVDBObjectHasIdenticalHash( self ) :
		sourcePath = self.dataDir / "smoke.vdb"
		vdbObject = IECoreVDB.VDBObject.load( str( sourcePath ) )
		vdbObjectCopy = vdbObject.copy()

		self.assertEqual( vdbObject.hash(), vdbObjectCopy.hash() )

	def testCanGetGridFromObject( self ) :
		sourcePath = self.dataDir /"smoke.vdb"
		vdbObject = IECoreVDB.VDBObject.load( str( sourcePath ) )

		field = vdbObject.writableField( "density" )
		self.assertIsNotNone( field )
		self.assertEqual( field.grid().leafCount(), 3117)

	def testIfDifferentFromFile( self ) :
		sourcePath = self.dataDir / "smoke.vdb"
		vdbObject = IECoreVDB.VDBObject.load( str( sourcePath ) )

		vdbObjectCopy = vdbObject.copy()

		self.assertEqual( vdbObject.fileName(), sourcePath.as_posix() )

		# getting a non const grid means the object could have changed from the file.
		densityField = vdbObject.writableField( "density" )
		self.assertEqual( vdbObject.fileName(), "" )

		self.assertEqual( vdbObjectCopy.fileName(), sourcePath.as_posix() )

		# remove the density grid and ensure we track the VDB object has changed from the file
		vdbObject2 = vdbObjectCopy.copy()
		self.assertEqual( vdbObject2.fileName(), sourcePath.as_posix() )
		vdbObject2.removeField( "density" )
		self.assertEqual( vdbObject2.fileName(), "" )

	def testCanAddGridFromOneObjectToAnother( self ) :
		smokeSourcePath = self.dataDir / "smoke.vdb"
		smoke = IECoreVDB.VDBObject.load( str( smokeSourcePath ) )
		h = smoke.hash()
		self.assertEqual( smoke.fileName(), smokeSourcePath.as_posix() )

		sphereSourcePath = self.dataDir / "sphere.vdb"
		sphere = IECoreVDB.VDBObject.load( str( sphereSourcePath ) )
		self.assertEqual( sphere.fileName(), sphereSourcePath.as_posix() )

		sphereField = sphere.writableField( "ls_sphere" )
		self.assertIsNotNone( sphereField )
		smoke.insertField( "ls_sphere", sphereField.grid() )
		self.assertEqual( smoke.fileName(), "" )

		self.assertEqual( set( smoke.fieldNames() ), set( ['ls_sphere', 'density'] ) )
		h1 = smoke.hash()

		self.assertNotEqual( h, h1 )

	# This demonstrates a problem in that you can modify a grid in python
	# and the hash on the VDBObject isn't updated correctly unless we
	# insert again into the VDBObject
	def testModifyingGridModifiesHash( self ) :
		sourcePath = self.dataDir / "smoke.vdb"
		smoke = IECoreVDB.VDBObject.load( str( sourcePath ) )
		h = smoke.hash()

		densityField = smoke.writableField( "density" )
		self.assertIsNotNone( densityField )

		h2 = smoke.hash()
		self.assertNotEqual( h2, h )  # Getting the `writableField` makes the hashes different
		densityGrid = densityField.grid()

		h3 = smoke.hash()
		self.assertEqual( h3, h2 )  # Just getting the grid does not change the hash

		def incValue( value ) :
			return value + 1

		densityGrid.mapAll( incValue )

		h4 = smoke.hash()
		self.assertEqual( h4, h3 )  # Still not changed, VDBObject doesn't know about the change to the grid

		smoke.insertField( "density", densityGrid )
		h5 = smoke.hash()
		self.assertNotEqual( h5, h4 )  # Now that it knows about the grid change, the hash is different

		densityField2 = smoke.writableField( "density" )
		self.assertFalse( densityField2 is densityField )
		h6 = smoke.hash()
		self.assertEqual( h6, h5 )  # The field was already writable, so nothing has changed

	def testWritableFieldMakesACopy( self ) :
		sourcePath = self.dataDir / "smoke.vdb"
		smoke = IECoreVDB.VDBObject.load( str( sourcePath ) )
		smoke2 = smoke.copy()

		self.assertEqual( smoke, smoke2 )
		self.assertFalse( smoke is smoke2 )

		densityField = smoke.writableField( "density" )
		densityField2 = smoke2.writableField( "density" )

		self.assertEqual( densityField.hash(), densityField2.hash() )
		self.assertFalse( densityField is densityField2 )

		densityGrid = densityField.grid()
		densityGrid2 = densityField2.grid()
		self.assertFalse( densityGrid is densityGrid2 )

		def incValue( value ) :
			return value + 1

		densityGrid2.mapAll( incValue )

		d2Value = next( densityGrid2.citerAllValues() )
		dValue = next( densityGrid.citerAllValues() )

		self.assertEqual( d2Value.value, dValue.value + 1 )

		# we've requested mutable grids from both vdb objects so they could have been edited.
		self.assertEqual( smoke.fileName(), "" )
		self.assertEqual( smoke2.fileName(), "" )

	def testEquality( self ) :

		vdbObject = IECoreVDB.VDBObject.load( str( self.dataDir / "smoke.vdb" ) )
		self.assertEqual( vdbObject, vdbObject )

		vdbObject2 = vdbObject.copy()
		field2 = vdbObject2.writableField( "density" )
		self.assertNotEqual( vdbObject, vdbObject2 )

		vdbObject3 = vdbObject2.copy()
		self.assertEqual( vdbObject2, vdbObject3 )

		field2.grid().mapAll( lambda value : value + 1 )

		self.assertEqual( vdbObject3, vdbObject3 )
		self.assertEqual( vdbObject2, vdbObject3 )  # Haven't inserted grid yet, VDBObject thinks they're still equal

		vdbObject2.insertField( "density", field2.grid() )
		self.assertNotEqual( vdbObject2, vdbObject3 )  # Inserting the field makes them different

		self.assertNotEqual( vdbObject, vdbObject2 )
		self.assertNotEqual( vdbObject, vdbObject3 )

	def testFieldOrder( self ) :

		vdbObjects = IECoreVDB.VDBObject.loadAll( str( self.dataDir / "multiGrid.vdb" ) )
		self.assertEqual( len( vdbObjects ), 2 )

		desiredFields = { "density" : 0, "temperature" : 0, "flame" : 0, "vel" : 0 }
		fields = { f : vdbObjects[0].writableField( f ).index() for f in vdbObjects[0].fieldNames() }
		self.assertEqual( fields, desiredFields )

		desiredFields = { "density" : 1, "temperature" : 1, "flame" : 1, "vel" : 1 }
		fields = { f : vdbObjects[1].writableField( f ).index() for f in vdbObjects[1].fieldNames() }
		self.assertEqual( fields, desiredFields )

		# This VDB is the same as `multiGrid.vdb` but with one of the `flame` grids removed.
		vdbObjects = IECoreVDB.VDBObject.loadAll( str( self.dataDir / "multiGridSingleFlameGrid.vdb" ) )
		self.assertEqual( len( vdbObjects ), 2 )

		desiredFields = { "density" : 0, "temperature" : 0, "flame" : None, "vel" : 0 }
		fields = { f : vdbObjects[0].writableField( f ).index() for f in vdbObjects[0].fieldNames() }
		self.assertEqual( fields, desiredFields )

		desiredFields = { "density" : 1, "temperature" : 1, "vel" : 1 }
		fields = { f : vdbObjects[1].writableField( f ).index() for f in vdbObjects[1].fieldNames() }
		self.assertEqual( fields, desiredFields )

	def testInsertIndividualFields( self ) :

		vdbObjects = IECoreVDB.VDBObject.loadAll( str( self.dataDir / "multiGrid.vdb" ) )
		fields = vdbObjects[0].fieldNames()

		self.assertGreater( len( vdbObjects ), 0 )
		self.assertGreater( len( fields ), 0 )

		for i in range( 0, len( vdbObjects ) ) :
			newObject = IECoreVDB.VDBObject()
			for f in fields :
				newObject.insertField( str( self.dataDir / "multiGrid.vdb" ), f, f, i )

			self.assertEqual( newObject, vdbObjects[i] )

if __name__ == "__main__":
	unittest.main()
