##########################################################################
#
#  Copyright (c) 2026, Image Engine Design Inc. All rights reserved.
#
#  Redistribution and use in source and binary forms, with or without
#  modification, are permitted provided that the following conditions are
#  met:
#
#     * Redistributions of source code must retain the above copyright
#       notice, this list of conditions and the following disclaimer.
#
#     * Redistributions in binary form must reproduce the above copyright
#       notice, this list of conditions and the following disclaimer in the
#       documentation and/or other materials provided with the distribution.
#
#     * Neither the name of Image Engine Design nor the names of any
#       other contributors to this software may be used to endorse or
#       promote products derived from this software without specific prior
#       written permission.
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
import unittest

import IECore
import IECoreScene

class SpherePrimitiveTest( unittest.TestCase ) :

	def testConstructorAndAccessors( self ) :

		p = IECoreScene.SpherePrimitive()
		self.assertEqual( p.radius(), 1 )
		self.assertEqual( p.zMin(), -1 )
		self.assertEqual( p.zMax(), 1 )
		self.assertEqual( p.thetaMax(), 360 )

		p = IECoreScene.SpherePrimitive( 2, -0.5, 0.5, 180 )
		self.assertEqual( p.radius(), 2 )
		self.assertEqual( p.zMin(), -0.5 )
		self.assertEqual( p.zMax(), 0.5 )
		self.assertEqual( p.thetaMax(), 180 )

		p.setRadius( 1 )
		p.setZMin( -1 )
		p.setZMax( 1 )
		p.setThetaMax( 360 )
		self.assertEqual( p.radius(), 1 )
		self.assertEqual( p.zMin(), -1 )
		self.assertEqual( p.zMax(), 1 )
		self.assertEqual( p.thetaMax(), 360 )

	def testTopologyHash( self ) :

		a = IECoreScene.SpherePrimitive( 2, -1, 1, 360 )
		b = IECoreScene.SpherePrimitive( 3, -1, 1, 360 )
		c = IECoreScene.SpherePrimitive( 3, -1, 1, 180 )

		# A change in radius should be possible to motion blur, so it must not be part of the
		# topology.
		self.assertEqual( a.topologyHash(), b.topologyHash() )

		# A change in thetaMax is more ambiguous - if it's equal to 360, the sphere will quite
		# possibly be rendered differently. We're not actually worried about motion blur of
		# partial spheres, so currently thetaMax is included in the topologyHash.
		self.assertNotEqual( b.topologyHash(), c.topologyHash() )

		# Any difference should cause the hash() to change
		self.assertNotEqual( a.hash(), b.hash() )
		self.assertNotEqual( b.hash(), c.hash() )
		self.assertNotEqual( c.hash(), a.hash() )

	def testCopyAndEquality( self ) :

		p = IECoreScene.SpherePrimitive( 2, -0.5, 0.5, 180 )
		pp = p.copy()
		self.assertEqual( p, pp )

	def testSaveAndLoad( self ) :

		p = IECoreScene.SpherePrimitive( 2, -0.5, 0.5, 180 )

		io = IECore.IndexedIO.create( os.path.join( "test", "IECore", "sphere.fio" ), IECore.IndexedIO.OpenMode.Write )
		p.save( io, "test" )
		pp = IECore.Object.load( io, "test" )

		self.assertNotEqual( b.topologyHash(), c.topologyHash() )

	def testCopyAndEquality( self ) :

		p = IECoreScene.SpherePrimitive( 2, -0.5, 0.5, 180 )
		pp = p.copy()
		self.assertEqual( p, pp )

	def testSaveAndLoad( self ) :

		p = IECoreScene.SpherePrimitive( 2, -0.5, 0.5, 180 )

		io = IECore.IndexedIO.create( os.path.join( "test", "IECore", "sphere.fio" ), IECore.IndexedIO.OpenMode.Write )
		p.save( io, "test" )
		pp = IECore.Object.load( io, "test" )

		self.assertEqual( p, pp )

	def tearDown( self ) :

		if os.path.isfile( os.path.join( "test", "IECore", "sphere.fio" ) ) :
			os.remove( os.path.join( "test", "IECore", "sphere.fio" ) )

if __name__ == "__main__":
	unittest.main()
