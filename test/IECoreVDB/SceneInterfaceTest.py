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

import imath

import IECore
import IECoreScene
import IECoreVDB

from VDBTestCase import VDBTestCase

class SceneInterfaceTest( VDBTestCase ) :
	def setUp( self ) :
		VDBTestCase.setUp( self )
		self.__multiSourcePath = self.dataDir / "multiGrid.vdb"
		self.__singleSourcePath = self.dataDir / "smoke.vdb"

	def testVDBChildNames( self ) :

		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )
		self.assertEqual( singleInterface.childNames(), ["vdb"] )

		multiInterface = IECoreScene.SceneInterface.create( str( self.__multiSourcePath ), IECore.IndexedIO.OpenMode.Read )
		self.assertEqual( multiInterface.childNames(), ["vdb", "vdb1"] )

		singleFlameInterface = IECoreScene.SceneInterface.create( str( self.dataDir / "multiGridSingleFlameGrid.vdb" ), IECore.IndexedIO.OpenMode.Read )
		self.assertEqual( singleFlameInterface.childNames(), ["vdb", "vdb1"] )

	def testCanGetChildVDBLocation( self ):
		multipleInterface = IECoreScene.SceneInterface.create( str( self.__multiSourcePath ), IECore.IndexedIO.OpenMode.Read )
		for child in [ "vdb", "vdb1" ] :
			with self.subTest( child = child ) :
				self.assertEqual( multipleInterface.hasChild(child), True)
				childSceneInterface = multipleInterface.child(child)
				self.assertEqual( childSceneInterface.childNames(), [])

	def testIdentityTransform( self ) :
		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )
		matrixArray = [
			1, 0, 0, 0,
			0, 1, 0, 0,
			0, 0, 1, 0,
			0, 0, 0, 1
		]

		m44 = imath.M44d( *matrixArray )
		m44Data = IECore.M44dData( m44 )

		transformData = singleInterface.readTransform( 0.0 )
		self.assertEqual(transformData, m44Data)

		transform = singleInterface.readTransformAsMatrix( 0.0 )
		self.assertEqual(transform, m44)

	def testCanReadBounds( self ) :
		singleInterface = IECoreScene.SceneInterface.create( str( self.__multiSourcePath ), IECore.IndexedIO.OpenMode.Read )
		bound = singleInterface.readBound( 0.0 )

		expectedBound = imath.Box3d(
			imath.V3d( [-6.9, -0.1, -2.0] ),
			imath.V3d( [26.7, 6.4, 5.3] )
		)

		for i in range( 0, 3 ) :
			self.assertAlmostEqual( bound.min()[i], expectedBound.min()[i], places = 5 )
			self.assertAlmostEqual( bound.max()[i], expectedBound.max()[i], places = 5 )

	def testReadSingleVDBObject( self ) :
		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )

		self.assertEqual( singleInterface.hasObject(), True )
		self.assertEqual( singleInterface.fileName(), self.__singleSourcePath.as_posix() )
		self.assertEqual( singleInterface.pathAsString(), "/" )
		self.assertEqual( singleInterface.name(), "" )
		self.assertEqual( singleInterface.hasBound(), True )

		vdb = singleInterface.child( "vdb" )
		vdbObject = vdb.readObject( 0.0 )

		self.assertTrue( isinstance( vdbObject, IECoreVDB.VDBObject ) )
		self.assertEqual( set( vdbObject.fieldNames() ), { "density" } )

	def testReadMultiVDBObject( self ) :
		multiInterface = IECoreScene.SceneInterface.create( str( self.__multiSourcePath ), IECore.IndexedIO.OpenMode.Read )

		self.assertEqual( multiInterface.hasObject(), True )
		self.assertEqual( multiInterface.fileName(), self.__multiSourcePath.as_posix() )
		self.assertEqual( multiInterface.pathAsString(), "/" )
		self.assertEqual( multiInterface.name(), "" )
		self.assertEqual( multiInterface.hasBound(), True )

		for child in [ "vdb", "vdb1" ] :
			with self.subTest( child = child ) :
				vdb = multiInterface.child( child )
				vdbObject = vdb.readObject( 0.0 )

				self.assertTrue( isinstance( vdbObject, IECoreVDB.VDBObject ) )
				self.assertEqual( set( vdbObject.fieldNames() ), { "density", "flame", "vel", "temperature" } )

	def testHashesDontChangeOverTime( self ) :
		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )
		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.TransformHash, 0.0 ),
			singleInterface.hash( IECoreScene.SceneInterface.HashType.TransformHash, 1.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.AttributesHash, 0.0 ),
			singleInterface.hash( IECoreScene.SceneInterface.HashType.AttributesHash, 1.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.BoundHash, 0.0 ),
			singleInterface.hash( IECoreScene.SceneInterface.HashType.BoundHash, 1.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 ),
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 1.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 ),
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 1.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.HierarchyHash, 0.0 ),
			singleInterface.hash( IECoreScene.SceneInterface.HashType.HierarchyHash, 1.0 )
		)

	def testHashesForRootAndSingleVDBLocation( self ):
		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )

		childSceneInterface = singleInterface.child( "vdb" )

		self.assertNotEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 ),
			childSceneInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 )
		)

		self.assertNotEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 ),
			childSceneInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.BoundHash, 0.0 ),
			childSceneInterface.hash( IECoreScene.SceneInterface.HashType.BoundHash, 0.0 )
		)

	def testHashesForRootAndMultipleVDBLocations( self ):
		multipleInterface = IECoreScene.SceneInterface.create( str( self.__multiSourcePath ), IECore.IndexedIO.OpenMode.Read )
		for child in [ "vdb", "vdb1" ] :
			with self.subTest( child = child ) :
				childSceneInterface = multipleInterface.child( child )

				self.assertNotEqual(
					multipleInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 ),
					childSceneInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 )
				)

				self.assertNotEqual(
					multipleInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 ),
					childSceneInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 )
				)

				self.assertNotEqual(
					multipleInterface.hash( IECoreScene.SceneInterface.HashType.BoundHash, 0.0 ),
					childSceneInterface.hash( IECoreScene.SceneInterface.HashType.BoundHash, 0.0 )
				)

	def testHashesDifferentFiles( self ):
		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )

		sourcePath = self.dataDir / "sphere.vdb"
		sphereRoot = IECoreScene.SceneInterface.create( str( sourcePath ), IECore.IndexedIO.OpenMode.Read )

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 ),
			sphereRoot.hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 )
		)

		self.assertEqual(
			singleInterface.child("vdb").hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 ),
			sphereRoot.child("vdb").hash( IECoreScene.SceneInterface.HashType.ChildNamesHash, 0.0 )
		)

		self.assertEqual(
			singleInterface.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 ),
			sphereRoot.hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 )
		)

		self.assertNotEqual(
			singleInterface.child("vdb").hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 ),
			sphereRoot.child("vdb").hash( IECoreScene.SceneInterface.HashType.ObjectHash, 0.0 )
		)

	def testSets( self ):
		# VDB Scene doesn't support sets and it should return an empty set
		# and the hash should be unchanging for any location / setname / vdb file
		sourcePath = self.dataDir / "sphere.vdb"
		sphereRoot = IECoreScene.SceneInterface.create( str( sourcePath ), IECore.IndexedIO.OpenMode.Read )

		vdb = sphereRoot.child( "vdb" )

		# we don't support sets in vdb scenes
		self.assertEqual( vdb.setNames(), [] )

		# all locations should have the same setHash
		self.assertEqual( vdb.hashSet("a"), sphereRoot.hashSet("b") )

		smokeRoot = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )

		vdb2 = smokeRoot.child( "vdb" )
		self.assertEqual( vdb.hashSet("c"), vdb2.hashSet("d") )
		self.assertEqual( vdb2.hashSet("f"), smokeRoot.hashSet("e") )

	def testMissingChildBehaviour( self ) :
		interface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )

		with self.assertRaises( RuntimeError ) :
			interface.child( "noChildHere", IECoreScene.SceneInterface.MissingBehaviour.ThrowIfMissing )

		c = interface.child( "noChildHere", IECoreScene.SceneInterface.MissingBehaviour.NullIfMissing )
		self.assertEqual( c, None )

		with self.assertRaises( RuntimeError ):
			c = interface.child( "noChildHere", IECoreScene.SceneInterface.MissingBehaviour.CreateIfMissing )

	def testScene( self ) :
		for fileName in [ self.__singleSourcePath, self.__multiSourcePath ] :
			interface = IECoreScene.SceneInterface.create( str( fileName ), IECore.IndexedIO.OpenMode.Read )

			with self.assertRaises( RuntimeError ) :
				interface.scene( ["noChildHere"], IECoreScene.SceneInterface.MissingBehaviour.ThrowIfMissing )
			with self.assertRaises( RuntimeError ) :
				interface.scene( ["vdb5"], IECoreScene.SceneInterface.MissingBehaviour.ThrowIfMissing )

			c = interface.scene( ["noChildHere"], IECoreScene.SceneInterface.MissingBehaviour.NullIfMissing )
			self.assertEqual( c, None )
			c = interface.scene( ["vdb5"], IECoreScene.SceneInterface.MissingBehaviour.NullIfMissing )
			self.assertEqual( c, None )

			with self.assertRaises( RuntimeError ):
				c = interface.scene( ["noChildHere"], IECoreScene.SceneInterface.MissingBehaviour.CreateIfMissing )
			with self.assertRaises( RuntimeError ):
				c = interface.scene( ["vdb5"], IECoreScene.SceneInterface.MissingBehaviour.CreateIfMissing )

			c = interface.scene( ["vdb"] )
			self.assertIsNotNone( c )

			gc = c.scene( ["vdb"] )
			self.assertEqual( gc.path(), [ "vdb" ] )
			self.assertEqual( c.readObject( 0 ), gc.readObject( 0 ) )

	def testHasChild( self ) :
		missingChildNames = [ "noChildHere", "vdb5", "vdbNotANumber", "vdb[ImInABracket]", "vdb[-1]" ]

		singleInterface = IECoreScene.SceneInterface.create( str( self.__singleSourcePath ), IECore.IndexedIO.OpenMode.Read )
		self.assertTrue( singleInterface.hasChild("vdb") )

		for n in missingChildNames :
			with self.subTest( n = n ) :
				self.assertFalse( singleInterface.hasChild( n ) )

		vdb = singleInterface.child( "vdb" )
		for n in missingChildNames :
			with self.subTest( n = n ) :
				self.assertFalse( vdb.hasChild( n ) )

		multiInterface = IECoreScene.SceneInterface.create( str( self.__multiSourcePath ), IECore.IndexedIO.OpenMode.Read )
		self.assertTrue( multiInterface.hasChild( "vdb" ) )

		for n in missingChildNames :
			with self.subTest( n = n ) :
				self.assertFalse( multiInterface.hasChild( n ) )

		vdb = multiInterface.child( "vdb" )
		for n in missingChildNames :
			with self.subTest( n = n ) :
				self.assertFalse( vdb.hasChild( n ) )

	def testEmptyFile( self ) :
		missingInterface = IECoreScene.SceneInterface.create( str( self.dataDir / "empty.vdb" ), IECore.IndexedIO.OpenMode.Read )

		self.assertEqual( missingInterface.childNames(), [ "vdb" ] )

		vdb = missingInterface.child( "vdb" )
		self.assertIsNotNone( vdb )
		self.assertEqual( vdb.readObject( 0 ), IECoreVDB.VDBObject() )

		vdb = missingInterface.scene( ["vdb"] )
		self.assertIsNotNone( vdb )
		self.assertEqual( vdb.readObject( 0 ), IECoreVDB.VDBObject() )


if __name__ == "__main__":
	unittest.main()
