
#include "cbase.h"

#include "vjolt_querymodel.h"
#include "vjolt_collide.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-------------------------------------------------------------------------------------------------

JoltCollisionQuery::JoltCollisionQuery( JPH::Shape *pShape )
	: m_pShape ( pShape )
{
	m_Triangles.resize( ConvexCount() );
	for ( int c = 0; c < ConvexCount(); ++c )
	{
		const JPH::Shape *shape = pShape;
		JPH::Mat44 transform = JPH::Mat44::sIdentity();
		if ( const auto *compound = GetCompoundShape( pShape ) )
		{
			const auto &sub = compound->GetSubShape( c );
			shape = sub.mShape.GetPtr();
			transform = JPH::Mat44::sTranslation( compound->GetCenterOfMass() ) * sub.GetLocalTransformNoScale( JPH::Vec3::sReplicate(1) ) * JPH::Mat44::sTranslation( -shape->GetCenterOfMass() );
		}
		while ( shape->GetSubType() == JPH::EShapeSubType::RotatedTranslated )
		{
			const auto *decorated = static_cast<const JPH::RotatedTranslatedShape *>(shape);
			transform = transform * JPH::Mat44::sRotationTranslation( decorated->GetRotation(), decorated->GetPosition() );
			shape = decorated->GetInnerShape();
		}
		std::vector<std::vector<Vector>> faces;
		std::vector<VJoltSurfaceTriangle> surfaceTriangles;
		if ( VJolt_GetSurfaceTriangles(shape,surfaceTriangles) )
			for ( const auto &triangle : surfaceTriangles )
				faces.push_back({JoltToSource::Distance(triangle.vertices[0]),JoltToSource::Distance(triangle.vertices[1]),JoltToSource::Distance(triangle.vertices[2])});
		else if ( !VJolt_GetConvexFaces( shape, faces ) ) continue;
		for ( const auto &face : faces )
			for ( size_t t = 1; t + 1 < face.size(); ++t )
			{
				Triangle triangle;
				const JPH::Vec3 a = SourceToJolt::Distance(face[0]), b = SourceToJolt::Distance(face[t]), d = SourceToJolt::Distance(face[t+1]);
				triangle.normal = (b-a).Cross(d-a).NormalizedOr(JPH::Vec3::sAxisZ());
				triangle.localVertices[0]=a; triangle.localVertices[1]=b; triangle.localVertices[2]=d;
				triangle.vertices[0] = JoltToSource::Distance(transform*a);
				triangle.vertices[1] = JoltToSource::Distance(transform*b);
				triangle.vertices[2] = JoltToSource::Distance(transform*d);
				m_Triangles[c].push_back(triangle);
			}
	}
}

//-------------------------------------------------------------------------------------------------

int JoltCollisionQuery::ConvexCount()
{
	const JPH::StaticCompoundShape *pCompoundShape = GetCompoundShape( m_pShape );
	if ( pCompoundShape )
		return int( pCompoundShape->GetNumSubShapes() );

	// If we aren't a compound shape, then we have one.
	return 1;
}

int JoltCollisionQuery::TriangleCount( int convexIndex )
{
	if ( !m_Triangles[convexIndex].empty() ) return int(m_Triangles[convexIndex].size());
	return ActOnSubShape<int, JPH::Shape>( m_pShape, convexIndex, []( const JPH::Shape* pShape ) -> int
	{
		JPH::Shape::Stats stats = pShape->GetStats();
		return stats.mNumTriangles;
	} );
}

//-------------------------------------------------------------------------------------------------

unsigned int JoltCollisionQuery::GetGameData( int convexIndex )
{
	return ActOnSubShape<unsigned int, JPH::Shape>( m_pShape, convexIndex, [](const JPH::Shape *shape) { return static_cast<unsigned int>(shape->GetUserData()); } );
}

//-------------------------------------------------------------------------------------------------

void JoltCollisionQuery::GetTriangleVerts( int convexIndex, int triangleIndex, Vector *verts )
{
	if ( !m_Triangles[convexIndex].empty() )
	{
		verts[0]=m_Triangles[convexIndex][triangleIndex].vertices[0];
		verts[1]=m_Triangles[convexIndex][triangleIndex].vertices[2];
		verts[2]=m_Triangles[convexIndex][triangleIndex].vertices[1];
		return;
	}
	ActOnSubShape<int, JPH::Shape>( m_pShape, convexIndex, [&]( const JPH::Shape* pShape ) -> int
	{
		static constexpr int kRequestedTriangles = 2048;

		JPH::Shape::GetTrianglesContext ctx;
		pShape->GetTrianglesStart( ctx, JPH::AABox::sBiggest(), JPH::Vec3::sZero(), JPH::Quat::sIdentity(), JPH::Vec3( 1.0f, 1.0f, 1.0f ) );
		int i = 0;
		for ( ;; )
		{
			JPH::Float3 vertices[ kRequestedTriangles * 3 ];
			int count = pShape->GetTrianglesNext( ctx, kRequestedTriangles, vertices, nullptr /* materials */ );
			if ( count == 0 )
				break;

			if ( triangleIndex >= i && triangleIndex < i + count )
			{
				verts[ 0 ] = JoltToSource::Distance( vertices[ ( triangleIndex % kRequestedTriangles ) * 3 + 0 ] );
				verts[ 1 ] = JoltToSource::Distance( vertices[ ( triangleIndex % kRequestedTriangles ) * 3 + 1 ] );
				verts[ 2 ] = JoltToSource::Distance( vertices[ ( triangleIndex % kRequestedTriangles ) * 3 + 2 ] );
				return 0;
			}

			i += kRequestedTriangles;
		}

		return 1;
	} );

}

void JoltCollisionQuery::SetTriangleVerts( int convexIndex, int triangleIndex, const Vector *verts )
{
	Log_Stub( LOG_VJolt );
}

//-------------------------------------------------------------------------------------------------

int JoltCollisionQuery::GetTriangleMaterialIndex( int convexIndex, int triangleIndex )
{
	if ( !m_Triangles[convexIndex].empty() )
		return ActOnSubShape<int, JPH::Shape>( m_pShape, convexIndex, [&](const JPH::Shape *shape) {
			std::vector<VJoltSurfaceTriangle> triangles;
			if(VJolt_GetSurfaceTriangles(shape,triangles) && triangleIndex<int(triangles.size())) return triangles[triangleIndex].material;
			return VJolt_GetTriangleMaterial(shape->GetMaterial(JPH::SubShapeID()),m_Triangles[convexIndex][triangleIndex].normal);
		} );
	return ActOnSubShape<int, JPH::Shape>( m_pShape, convexIndex, [&]( const JPH::Shape *shape )
	{
		JPH::Shape::GetTrianglesContext context;
		shape->GetTrianglesStart( context, JPH::AABox::sBiggest(), JPH::Vec3::sZero(), JPH::Quat::sIdentity(), JPH::Vec3::sReplicate( 1.0f ) );
		constexpr int batch = JPH::Shape::cGetTrianglesMinTrianglesRequested;
		JPH::Float3 vertices[ batch * 3 ];
		const JPH::PhysicsMaterial *materials[ batch ];
		for ( int offset = 0;; )
		{
			const int count = shape->GetTrianglesNext( context, batch, vertices, materials );
			if ( count == 0 ) return 0;
			if ( triangleIndex >= offset && triangleIndex < offset + count )
			{
				const int t = triangleIndex - offset;
				const JPH::Vec3 normal = ( JPH::Vec3( vertices[t*3+1] ) - JPH::Vec3( vertices[t*3] ) ).Cross( JPH::Vec3( vertices[t*3+2] ) - JPH::Vec3( vertices[t*3] ) ).NormalizedOr( JPH::Vec3::sAxisZ() );
				return VJolt_GetTriangleMaterial( materials[t], normal );
			}
			offset += count;
		}
	} );
}

void JoltCollisionQuery::SetTriangleMaterialIndex( int convexIndex, int triangleIndex, int index7bits )
{
	if ( convexIndex >= 0 && convexIndex < int(m_Triangles.size()) && triangleIndex >= 0 && triangleIndex < int(m_Triangles[convexIndex].size()) )
	{
		const bool updated = ActOnSubShape<bool,JPH::Shape>(m_pShape,convexIndex,[&](const JPH::Shape *shape) {
			std::vector<VJoltSurfaceTriangle> triangles;
			if ( !VJolt_GetSurfaceTriangles(shape,triangles) )
			{
				triangles.reserve(m_Triangles[convexIndex].size());
				const JPH::PhysicsMaterial *material = shape->GetMaterial(JPH::SubShapeID());
				for ( const auto &cached : m_Triangles[convexIndex] )
					triangles.push_back({{cached.localVertices[0],cached.localVertices[1],cached.localVertices[2]},VJolt_GetTriangleMaterial(material,cached.normal)});
			}
			if ( triangleIndex >= int(triangles.size()) ) return false;
			triangles[triangleIndex].material = index7bits;
			return VJolt_SetSurfaceTriangles(const_cast<JPH::Shape *>(shape),triangles);
		});
		if ( updated ) return;
	}
	Log_Stub( LOG_VJolt );
}

//-------------------------------------------------------------------------------------------------
