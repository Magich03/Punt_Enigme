//=================================================================================================
//
// IVP compact surface writer for VJolt (included by vjolt_collide.cpp inside namespace ivp_compat).
//
// Map compilers (vbsp) and model compilers store collision models with
// IPhysicsCollision::CollideWrite. VJolt reads the IVP "compact surface" format (VPHY header,
// IVPS surface, ledge tree, compact ledges with triangles/edges and 16 byte points), which is what
// retail Portal 2 maps and models contain, so CollideWrite writes that same format back:
//  - every convex piece (convex hull, box, through rotated/translated and compound shapes) becomes
//    one compact ledge (its faces fan-triangulated, edges linked to their twin edges);
//  - mesh (polysoup) triangles become two-sided single-triangle ledges, like IVP does;
//  - the convex's game data (SetConvexGameData: brush contents) goes to the ledge client_data;
//  - ledges are put in a binary ledge tree of bounding spheres (median split).
// IVP uses meters with ivp = ( x, -z, y ) relative to Source/Jolt axes.
//
//=================================================================================================

struct WriterLedge
{
	std::vector< JPH::Vec3 >	points;			// Jolt space (meters)
	std::vector< uint32 >		triangles;		// 3 point indices per triangle, outward winding
	uint32						clientData = 0;
	std::vector< int > materials;
	JPH::Vec3					center = JPH::Vec3::sZero();
	float						radius = 0.0f;
};

static int WriterAddPoint( WriterLedge &ledge, JPH::Vec3Arg v )
{
	for ( size_t i = 0; i < ledge.points.size(); i++ )
	{
		if ( ( ledge.points[ i ] - v ).LengthSq() < 1e-10f )
			return int( i );
	}
	ledge.points.push_back( v );
	return int( ledge.points.size() - 1 );
}

static void WriterAddPolygon( WriterLedge &ledge, const std::vector< JPH::Vec3 > &polygon )
{
	std::vector< int > indices;
	for ( const JPH::Vec3 &v : polygon )
	{
		const int index = WriterAddPoint( ledge, v );
		if ( indices.empty() || indices.back() != index )
			indices.push_back( index );
	}
	if ( indices.size() > 1 && indices.front() == indices.back() )
		indices.pop_back();
	for ( size_t i = 1; i + 1 < indices.size(); i++ )
	{
		ledge.triangles.push_back( indices[ 0 ] );
		ledge.triangles.push_back( indices[ i ] );
		ledge.triangles.push_back( indices[ i + 1 ] );
	}
}

// Collects ledges of pShape; transform maps the shape's local space into the collide's space.
static void WriterCollectLedges( const JPH::Shape *pShape, JPH::Mat44Arg transform, std::vector< WriterLedge > &outLedges )
{
	std::vector<VJoltSurfaceTriangle> triangles;
	if ( VJolt_GetSurfaceTriangles(pShape,triangles) )
	{
		if(pShape->GetSubType()==JPH::EShapeSubType::Mesh)
		{
			for(const auto &triangle:triangles)
			{
				WriterLedge ledge;
				ledge.clientData=uint32(pShape->GetUserData());
				ledge.points={transform*triangle.vertices[0],transform*triangle.vertices[1],transform*triangle.vertices[2]};
				ledge.triangles={0,1,2,0,2,1};
				ledge.materials={triangle.material,triangle.material};
				outLedges.push_back(std::move(ledge));
			}
			return;
		}
		WriterLedge ledge;
		ledge.clientData=uint32(pShape->GetUserData());
		for(const auto &triangle:triangles)
		{
			WriterAddPolygon(ledge,{transform*triangle.vertices[0],transform*triangle.vertices[1],transform*triangle.vertices[2]});
			ledge.materials.resize(ledge.triangles.size()/3,triangle.material);
		}
		if(!ledge.triangles.empty()) outLedges.push_back(std::move(ledge));
		return;
	}
	switch ( pShape->GetSubType() )
	{
		case JPH::EShapeSubType::RotatedTranslated:
		{
			const JPH::RotatedTranslatedShape *pDecorated = static_cast< const JPH::RotatedTranslatedShape * >( pShape );
			WriterCollectLedges( pDecorated->GetInnerShape(),
				transform * JPH::Mat44::sRotationTranslation( pDecorated->GetRotation(), pDecorated->GetPosition() ), outLedges );
			return;
		}

		case JPH::EShapeSubType::StaticCompound:
		case JPH::EShapeSubType::MutableCompound:
		{
			const JPH::CompoundShape *pCompound = static_cast< const JPH::CompoundShape * >( pShape );
			const JPH::Mat44 toCompoundLocal = transform * JPH::Mat44::sTranslation( pCompound->GetCenterOfMass() );
			for ( uint i = 0; i < pCompound->GetNumSubShapes(); i++ )
			{
				const JPH::CompoundShape::SubShape &sub = pCompound->GetSubShape( i );
				const JPH::Shape *pChild = sub.mShape;
				WriterCollectLedges( pChild,
					toCompoundLocal * sub.GetLocalTransformNoScale( JPH::Vec3::sReplicate( 1.0f ) ) * JPH::Mat44::sTranslation( -pChild->GetCenterOfMass() ),
					outLedges );
			}
			return;
		}

		case JPH::EShapeSubType::ConvexHull:
		{
			const JPH::ConvexHullShape *pHull = static_cast< const JPH::ConvexHullShape * >( pShape );
			const JPH::Vec3 vCenterOfMass = pHull->GetCenterOfMass();
			WriterLedge ledge;
			ledge.clientData = uint32( pShape->GetUserData() );
			std::vector< uint > indices;
			for ( uint face = 0; face < pHull->GetNumFaces(); face++ )
			{
				indices.resize( pHull->GetNumVerticesInFace( face ) );
				const uint nVertices = pHull->GetFaceVertices( face, uint( indices.size() ), indices.data() );
				std::vector< JPH::Vec3 > polygon;
				for ( uint i = 0; i < nVertices; i++ )
					polygon.push_back( transform * ( pHull->GetPoint( indices[ i ] ) + vCenterOfMass ) );
				WriterAddPolygon( ledge, polygon );
				if ( nVertices >= 3 )
				{
					const JPH::Vec3 normal = ( pHull->GetPoint( indices[1] ) - pHull->GetPoint( indices[0] ) ).Cross( pHull->GetPoint( indices[2] ) - pHull->GetPoint( indices[0] ) ).NormalizedOr( JPH::Vec3::sAxisZ() );
					const int material = VJolt_GetTriangleMaterial( pHull->GetMaterial( JPH::SubShapeID() ), normal );
					ledge.materials.resize( ledge.triangles.size() / 3, material );
				}
			}
			if ( !ledge.triangles.empty() )
				outLedges.push_back( std::move( ledge ) );
			return;
		}

		case JPH::EShapeSubType::Box:
		{
			const JPH::Vec3 vHalf = static_cast< const JPH::BoxShape * >( pShape )->GetHalfExtent();
			auto corner = [ & ]( int i )
			{
				return transform * JPH::Vec3( ( i & 1 ) ? vHalf.GetX() : -vHalf.GetX(), ( i & 2 ) ? vHalf.GetY() : -vHalf.GetY(), ( i & 4 ) ? vHalf.GetZ() : -vHalf.GetZ() );
			};
			static const int s_Faces[ 6 ][ 4 ] = { { 0, 4, 6, 2 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 2, 3, 1 }, { 4, 5, 7, 6 } };
			WriterLedge ledge;
			ledge.clientData = uint32( pShape->GetUserData() );
			for ( int f=0; f<6; ++f )
			{
				const auto &face=s_Faces[f];
				WriterAddPolygon( ledge, { corner( face[ 0 ] ), corner( face[ 1 ] ), corner( face[ 2 ] ), corner( face[ 3 ] ) } );
				JPH::Vec3 normal=JPH::Vec3::sZero();
				normal.SetComponent(f/2,(f&1)?1.0f:-1.0f);
				ledge.materials.resize(ledge.triangles.size()/3,VJolt_GetTriangleMaterial(pShape->GetMaterial(JPH::SubShapeID()),normal));
			}
			outLedges.push_back( std::move( ledge ) );
			return;
		}

		default:
		{
			// Meshes (polysoup) and anything else that can list its triangles: one two-sided
			// ledge per triangle, as IVP builds them from a polysoup.
			JPH::Shape::GetTrianglesContext context;
			pShape->GetTrianglesStart( context, JPH::AABox::sBiggest(), pShape->GetCenterOfMass(), JPH::Quat::sIdentity(), JPH::Vec3::sReplicate( 1.0f ) );
			JPH::Float3 vertices[ JPH::Shape::cGetTrianglesMinTrianglesRequested * 3 ];
			const JPH::PhysicsMaterial *materials[ JPH::Shape::cGetTrianglesMinTrianglesRequested ];
			for ( ;; )
			{
				const int count = pShape->GetTrianglesNext( context, JPH::Shape::cGetTrianglesMinTrianglesRequested, vertices, materials );
				if ( count <= 0 )
					break;
				for ( int t = 0; t < count; t++ )
				{
					const JPH::Vec3 a = transform * JPH::Vec3( vertices[ t * 3 + 0 ] );
					const JPH::Vec3 b = transform * JPH::Vec3( vertices[ t * 3 + 1 ] );
					const JPH::Vec3 c = transform * JPH::Vec3( vertices[ t * 3 + 2 ] );
					if ( ( b - a ).Cross( c - a ).LengthSq() < 1e-14f )
						continue;
					WriterLedge ledge;
					ledge.clientData = uint32( pShape->GetUserData() );
					ledge.points = { a, b, c };
					ledge.triangles = { 0, 1, 2, 0, 2, 1 };
					const JPH::Vec3 normal = ( JPH::Vec3( vertices[ t * 3 + 1 ] ) - JPH::Vec3( vertices[ t * 3 ] ) ).Cross( JPH::Vec3( vertices[ t * 3 + 2 ] ) - JPH::Vec3( vertices[ t * 3 ] ) ).Normalized();
					const int material = VJolt_GetTriangleMaterial( materials[ t ], normal );
					ledge.materials = { material, material };
					outLedges.push_back( std::move( ledge ) );
				}
			}
			return;
		}
	}
}

static void WriterPutIVPPoint( std::vector< char > &out, size_t offset, JPH::Vec3Arg v )
{
	const float p[ 4 ] = { v.GetX(), -v.GetZ(), v.GetY(), 0.0f };
	V_memcpy( &out[ offset ], p, sizeof( p ) );
}

static JPH::Vec3 WriterToIVP( JPH::Vec3Arg v )
{
	return JPH::Vec3( v.GetX(), -v.GetZ(), v.GetY() );
}

// Writes ledges [first, last) as a subtree at the end of out; returns the node's offset.
static size_t WriterWriteTree( std::vector< char > &out, std::vector< WriterLedge * > &ledges, size_t first, size_t last,
	const std::vector< size_t > &ledgeOffsets, const std::vector< WriterLedge * > &order )
{
	// Bounding sphere of the subtree (IVP space).
	JPH::AABox box;
	for ( size_t i = first; i < last; i++ )
	{
		for ( const JPH::Vec3 &p : ledges[ i ]->points )
			box.Encapsulate( WriterToIVP( p ) );
	}
	const JPH::Vec3 center = box.GetCenter();
	float radius = 0.0f;
	for ( size_t i = first; i < last; i++ )
	{
		for ( const JPH::Vec3 &p : ledges[ i ]->points )
			radius = std::max( radius, ( WriterToIVP( p ) - center ).Length() );
	}

	const size_t nodeOffset = out.size();
	out.resize( out.size() + sizeof( compactledgenode_t ), 0 );
	compactledgenode_t node = {};
	node.center[ 0 ] = center.GetX();
	node.center[ 1 ] = center.GetY();
	node.center[ 2 ] = center.GetZ();
	node.radius = radius;
	const JPH::Vec3 size = box.GetSize();
	for ( int axis = 0; axis < 3; axis++ )
	{
		const float flRatio = radius > 0.0f ? size[ axis ] / ( 2.0f * radius ) : 0.0f;
		node.box_sizes[ axis ] = (unsigned char)std::clamp( int( flRatio * 250.0f ) + 1, 0, 255 );
	}

	if ( last - first == 1 )
	{
		const size_t index = std::find( order.begin(), order.end(), ledges[ first ] ) - order.begin();
		node.offset_right_node = 0;
		node.offset_compact_ledge = int( ledgeOffsets[ index ] ) - int( nodeOffset );
		V_memcpy( &out[ nodeOffset ], &node, sizeof( node ) );
		return nodeOffset;
	}

	// Median split along the longest axis; the left child directly follows the node.
	int axis = 0;
	if ( size.GetY() > size[ axis ] ) axis = 1;
	if ( size.GetZ() > size[ axis ] ) axis = 2;
	std::sort( ledges.begin() + first, ledges.begin() + last, [ axis ]( const WriterLedge *a, const WriterLedge *b )
	{
		return WriterToIVP( a->center )[ axis ] < WriterToIVP( b->center )[ axis ];
	} );
	const size_t middle = first + ( last - first ) / 2;
	WriterWriteTree( out, ledges, first, middle, ledgeOffsets, order );
	const size_t rightOffset = WriterWriteTree( out, ledges, middle, last, ledgeOffsets, order );
	node.offset_right_node = int( rightOffset ) - int( nodeOffset );
	node.offset_compact_ledge = 0;
	V_memcpy( &out[ nodeOffset ], &node, sizeof( node ) );
	return nodeOffset;
}

// The full CollideWrite payload: VPHY collide header, surface header, IVPS compact surface.
static std::vector< char > SerializeIVPCollide( const JPH::Shape *pShape )
{
	std::vector< WriterLedge > ledges;
	WriterCollectLedges( pShape, JPH::Mat44::sIdentity(), ledges );
	std::vector< char > out;
	if ( ledges.empty() )
		return out;

	for ( WriterLedge &ledge : ledges )
	{
		JPH::Vec3 sum = JPH::Vec3::sZero();
		for ( const JPH::Vec3 &p : ledge.points )
			sum += p;
		ledge.center = sum / float( ledge.points.size() );
	}

	const size_t headerSize = sizeof( collideheader_t ) + sizeof( compactsurfaceheader_t );
	out.resize( headerSize + sizeof( compactsurface_t ), 0 );
	const size_t surfaceOffset = headerSize;

	// Ledges: header + triangles, each followed by its points (16 byte aligned throughout).
	std::vector< size_t > ledgeOffsets;
	std::vector< WriterLedge * > order;
	for ( WriterLedge &ledge : ledges )
	{
		const int nTriangles = int( ledge.triangles.size() / 3 );
		const size_t ledgeOffset = out.size();
		const size_t ledgeBytes = sizeof( compactledge_t ) + nTriangles * sizeof( compacttriangle_t );
		const size_t pointsOffset = ledgeOffset + ledgeBytes;
		out.resize( pointsOffset + ledge.points.size() * 16, 0 );

		compactledge_t header = {};
		header.c_point_offset = int( pointsOffset - ledgeOffset );
		header.client_data = int( ledge.clientData );
		header.has_children_flag = 0;
		header.is_compact_flag = 1;
		header.size_div_16 = uint( ledgeBytes / 16 );
		header.n_triangles = short( nTriangles );
		V_memcpy( &out[ ledgeOffset ], &header, sizeof( header ) );

		// Directed edge (a,b) -> global edge slot, to link each edge with its twin (b,a).
		std::map< std::pair< uint32, uint32 >, int > edgeSlots;
		for ( int t = 0; t < nTriangles; t++ )
		{
			for ( int e = 0; e < 3; e++ )
				edgeSlots[ { ledge.triangles[ t * 3 + e ], ledge.triangles[ t * 3 + ( e + 1 ) % 3 ] } ] = t * 4 + 1 + e;
		}
		for ( int t = 0; t < nTriangles; t++ )
		{
			compacttriangle_t triangle = {};
			triangle.tri_index = uint( t );
			triangle.pierce_index = uint( nTriangles > 1 ? ( t + nTriangles / 2 ) % nTriangles : 0 );
			triangle.material_index = ledge.materials.empty() ? 0 : ledge.materials[ t ];
			triangle.is_virtual = 0;
			for ( int e = 0; e < 3; e++ )
			{
				const uint32 a = ledge.triangles[ t * 3 + e ];
				const uint32 b = ledge.triangles[ t * 3 + ( e + 1 ) % 3 ];
				const auto twin = edgeSlots.find( { b, a } );
				triangle.c_three_edges[ e ].start_point_index = a;
				triangle.c_three_edges[ e ].opposite_index = twin != edgeSlots.end() ? twin->second - ( t * 4 + 1 + e ) : 0;
				triangle.c_three_edges[ e ].is_virtual = 0;
			}
			V_memcpy( &out[ ledgeOffset + sizeof( compactledge_t ) + t * sizeof( compacttriangle_t ) ], &triangle, sizeof( triangle ) );
		}
		for ( size_t i = 0; i < ledge.points.size(); i++ )
			WriterPutIVPPoint( out, pointsOffset + i * 16, ledge.points[ i ] );

		ledgeOffsets.push_back( ledgeOffset );
		order.push_back( &ledge );
	}

	// Ledge tree, then the surface header (offsets are relative to the compact surface).
	std::vector< WriterLedge * > treeLedges = order;
	const size_t rootOffset = WriterWriteTree( out, treeLedges, 0, treeLedges.size(), ledgeOffsets, order );
	while ( ( out.size() - surfaceOffset ) % 16 )
		out.push_back( 0 );

	// Mass properties in IVP space from the Jolt shape.
	const JPH::Vec3 massCenter = WriterToIVP( pShape->GetCenterOfMass() );
	float upperRadius = 0.0f;
	JPH::AABox ivpBox;
	for ( const WriterLedge &ledge : ledges )
	{
		for ( const JPH::Vec3 &p : ledge.points )
		{
			upperRadius = std::max( upperRadius, ( WriterToIVP( p ) - massCenter ).Length() );
			ivpBox.Encapsulate( WriterToIVP( p ) );
		}
	}
	const JPH::Vec3 extent = ivpBox.GetSize();

	compactsurface_t surface = {};
	surface.mass_center[ 0 ] = massCenter.GetX();
	surface.mass_center[ 1 ] = massCenter.GetY();
	surface.mass_center[ 2 ] = massCenter.GetZ();
	// Box approximation of the unit-mass rotation inertia, like IVP stores it.
	surface.rotation_inertia[ 0 ] = ( extent.GetY() * extent.GetY() + extent.GetZ() * extent.GetZ() ) / 12.0f;
	surface.rotation_inertia[ 1 ] = ( extent.GetX() * extent.GetX() + extent.GetZ() * extent.GetZ() ) / 12.0f;
	surface.rotation_inertia[ 2 ] = ( extent.GetX() * extent.GetX() + extent.GetY() * extent.GetY() ) / 12.0f;
	surface.upper_limit_radius = upperRadius;
	surface.max_factor_surface_deviation = 1;
	surface.byte_size = int( out.size() - surfaceOffset );
	surface.offset_ledgetree_root = int( rootOffset - surfaceOffset );
	surface.dummy[ 2 ] = IVP_COMPACT_SURFACE_ID;
	V_memcpy( &out[ surfaceOffset ], &surface, sizeof( surface ) );

	collideheader_t collideHeader = {};
	collideHeader.vphysicsID = VPHYSICS_COLLISION_ID;
	collideHeader.version = VPHYSICS_COLLISION_VERSION;
	collideHeader.modelType = COLLIDE_POLY;
	compactsurfaceheader_t surfaceHeader = {};
	surfaceHeader.surfaceSize = int( out.size() - surfaceOffset );
	// Projected areas of the bounds along each Source axis (Source units squared), used for drag.
	const float flInchesPerMeter = JoltToSource::Distance( 1.0f );
	surfaceHeader.dragAxisAreas = Vector( extent.GetY() * extent.GetZ(), extent.GetX() * extent.GetY(), extent.GetX() * extent.GetZ() ) * ( flInchesPerMeter * flInchesPerMeter );
	surfaceHeader.axisMapSize = 0;
	V_memcpy( &out[ 0 ], &collideHeader, sizeof( collideHeader ) );
	V_memcpy( &out[ sizeof( collideHeader ) ], &surfaceHeader, sizeof( surfaceHeader ) );
	return out;
}
