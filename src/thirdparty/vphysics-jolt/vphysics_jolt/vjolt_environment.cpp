//=================================================================================================
//
// Interface to a physics scene
// Physics environments are implemented as discrete JPH::PhysicsSystems.
// Portal and Portal 2 have two of these.
//
// Notes:
//  Josh: We always use BodyInterfaceNoLock and deal with unlocked bodies now.
//  Jolt starts to get very angry and asserts at us for doing that but we are never simulating
//  or having it do things while the bodies are technically unlocked -- but it doesn't matter.
//  We need to do this so we can assume the lock during the callbacks for collisions and stuff.
//
//=================================================================================================

#include "cbase.h"

#include <algorithm>
#include <cmath>
#include "coordsize.h"

#include "vjolt_callstack.h"
#include "vjolt_collide.h"
#include "vjolt_constraints.h"
#include "vjolt_controller_fluid.h"
#include "vjolt_controller_motion.h"
#include "vjolt_controller_player.h"
#include "vjolt_controller_shadow.h"
#include "vjolt_controller_vehicle.h"
#include "vjolt_debugrender.h"
#include "vjolt_layers.h"
#include "vjolt_object.h"
#include "vjolt_state_recorder_file.h"

#include "vjolt_environment.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-------------------------------------------------------------------------------------------------

// This is the max amount of rigid bodies that you can add to the physics system. If you try to add more you'll get an error.
static constexpr uint kMaxBodies = 16384;
static constexpr uintp kPhysicsRecordMarker = uintp( -1 );
static constexpr uint32 kPhysicsRecordVersion = 1;
static constexpr uint32 kObjectRecordVersion = 3;

static bool ReadPhysicsRecordHeader( JPH::StateRecorder &recorder, uintp &pointer, uint32 &version, uint32 maxVersion = kPhysicsRecordVersion )
{
	version = 0;
    pointer = 0;
	recorder.Read( pointer );
	if ( pointer == kPhysicsRecordMarker )
	{
		recorder.Read( version );
		if ( version < 1 || version > maxVersion )
			return false;
		recorder.Read( pointer );
	}
	return pointer != 0 && !static_cast< JPH::StreamIn & >( recorder ).IsFailed();
}

// This determines how many mutexes to allocate to protect rigid bodies from concurrent access. Set it to 0 for the default settings.
static constexpr uint kNumBodyMutexes = 0;

// This is the max amount of body pairs that can be queued at any time (the broad phase will detect overlapping
// body pairs based on their bounding boxes and will insert them into a queue for the narrowphase). If you make this buffer
// too small the queue will fill up and the broad phase jobs will start to do narrow phase work. This is slightly less efficient.
static constexpr uint kMaxBodyPairs = kMaxBodies;

// This is the maximum size of the contact constraint buffer. If more contacts (collisions between bodies) are detected than this
// number then these contacts will be ignored and bodies will start interpenetrating / fall through the world.
static constexpr uint kMaxContactConstraints = kMaxBodies;

static ConVar vjolt_linearcast( "vjolt_linearcast", "1", FCVAR_NONE, "Whether bodies will be created with linear cast motion quality (only takes effect after map restart)." );
static ConVar vjolt_enhanced_inactive_edge_detection( "vjolt_enhanced_inactive_edge_detection", "1", FCVAR_NONE, "Whether bodies will be created with enhanced inactive edge detection (only takes effect after map restart)." );
static ConVar vjolt_initial_simulation( "vjolt_initial_simulation", "0", FCVAR_NONE, "Whether to pre-settle physics objects on map load." );

static ConVar vjolt_substeps( "vjolt_substeps", "1", FCVAR_NONE, "Number of substeps to perform.", true, 0.0f, true, 8.0f );

static ConVar vjolt_velocity_steps( "vjolt_velocity_steps", "10", FCVAR_NONE, "Number of velocity steps to perform.", true, 0.0f, true, 64.0f );
static ConVar vjolt_position_steps( "vjolt_position_steps", "2", FCVAR_NONE, "Number of velocity steps to perform.", true, 0.0f, true, 64.0f );
static ConVar vjolt_deterministic( "vjolt_deterministic", "0", FCVAR_NONE, "Whether the simulation is deterministic or not." );

static ConVar vjolt_baumgarte_factor( "vjolt_baumgarte_factor", "0.2", FCVAR_NONE, "Baumgarte stabilization factor (how much of the position error to 'fix' in 1 update). Changing this may help with constraint stability. Requires a map restart to change.", true, 0.0f, true, 1.0f );

//-------------------------------------------------------------------------------------------------

class JoltObjectLayerPairFilter final : public JPH::ObjectLayerPairFilter
{
public:
	// Function that determines if two object layers can collide
	bool ShouldCollide( JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2 ) const override
	{
		switch ( inObject1 )
		{
		// NO_COLLIDE collides with nothing.
		case Layers::NO_COLLIDE:
			return	false;
		// NON_MOVING collides with moving objects and debris.
		case Layers::NON_MOVING_WORLD:
		case Layers::NON_MOVING_OBJECT:
			return	inObject2 == Layers::MOVING ||
					inObject2 == Layers::DEBRIS;
		// MOVING collides with moving and non-moving objects.
		case Layers::MOVING:
			return	inObject2 == Layers::MOVING ||
					inObject2 == Layers::NON_MOVING_WORLD ||
					inObject2 == Layers::NON_MOVING_OBJECT;
	
		// DEBRIS only collides with non-moving objects.
		case Layers::DEBRIS:
			return	inObject2 == Layers::NON_MOVING_WORLD || inObject2 == Layers::NON_MOVING_OBJECT;
		default:
			VJoltAssert( false );
			return false;
	}
};

private:
};

// BroadPhaseLayerInterface implementation
// This defines a mapping between object and broadphase layers.
class JoltBroadPhaseLayerInterface final : public JPH::BroadPhaseLayerInterface
{
public:
	JoltBroadPhaseLayerInterface()
	{
		// Create a mapping table from object to broad phase layer
		mObjectToBroadPhase[Layers::NON_MOVING_WORLD] = BroadPhaseLayers::NON_MOVING_WORLD;
		mObjectToBroadPhase[Layers::NON_MOVING_OBJECT] = BroadPhaseLayers::NON_MOVING_OBJECT;
		mObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
		mObjectToBroadPhase[Layers::NO_COLLIDE] = BroadPhaseLayers::NO_COLLIDE;
		mObjectToBroadPhase[Layers::DEBRIS] = BroadPhaseLayers::DEBRIS;
	}

	uint GetNumBroadPhaseLayers() const override
	{
		return Layers::NUM_LAYERS;
	}

	JPH::BroadPhaseLayer GetBroadPhaseLayer( JPH::ObjectLayer inLayer ) const override
	{
		VJoltAssert( inLayer < Layers::NUM_LAYERS );
		return mObjectToBroadPhase[inLayer];
	}

#if defined( JPH_EXTERNAL_PROFILE ) || defined( JPH_PROFILE_ENABLED )
	const char *GetBroadPhaseLayerName( JPH::BroadPhaseLayer inLayer ) const override
	{
		switch ( (JPH::BroadPhaseLayer::Type)inLayer )
		{
		case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING_WORLD:	return "NON_MOVING_WORLD";
		case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING_OBJECT:	return "NON_MOVING_OBJECT";
		case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::NO_COLLIDE:			return "NO_COLLIDE";
		case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::DEBRIS:				return "DEBRIS";
		case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::MOVING:				return "MOVING";
		default:																VJoltAssert( false ); return "INVALID";
		}
	}
#endif

private:
	JPH::BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

class JoltObjectVsBroadPhaseLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
	// Function that determines if two broadphase layers can collide
	bool ShouldCollide( JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2 ) const override
	{
		switch (inLayer1)
		{
		// NO_COLLIDE collides with nothing.
		case Layers::NO_COLLIDE:
			return false;

		// NON_MOVING collides with moving objects and debris.
		case Layers::NON_MOVING_WORLD:
		case Layers::NON_MOVING_OBJECT:
			return inLayer2 == BroadPhaseLayers::MOVING ||
				   inLayer2 == BroadPhaseLayers::DEBRIS;

		// MOVING collides with moving and non-moving objects.
		case Layers::MOVING:
			return inLayer2 == BroadPhaseLayers::MOVING ||
				   inLayer2 == BroadPhaseLayers::NON_MOVING_WORLD ||
				   inLayer2 == BroadPhaseLayers::NON_MOVING_OBJECT;
	
		// DEBRIS only collides with non-moving objects.
		case Layers::DEBRIS:
			return inLayer2 == BroadPhaseLayers::NON_MOVING_WORLD || inLayer2 == BroadPhaseLayers::NON_MOVING_OBJECT;

		default:
			VJoltAssert( false );
			return false;
		}
	}
private:
};

//-------------------------------------------------------------------------------------------------

static char s_szNextEnvironmentDumpPath[ MAX_PATH ];
static bool s_bShouldDumpEnvironmentClient = false;
static bool s_bShouldDumpEnvironmentServer = false;

CON_COMMAND( vjolt_environment_dump_client, "Dumps the next simulated environment to a .bin file" )
{
	s_bShouldDumpEnvironmentClient = true;
	V_strncpy( s_szNextEnvironmentDumpPath, args.Arg( 1 ), MAX_PATH );
}

CON_COMMAND( vjolt_environment_dump_server, "Dumps the next simulated environment to a .bin file" )
{
	s_bShouldDumpEnvironmentServer = true;
	V_strncpy( s_szNextEnvironmentDumpPath, args.Arg( 1 ), MAX_PATH );
}

//-------------------------------------------------------------------------------------------------

JoltBroadPhaseLayerInterface JoltPhysicsEnvironment::s_BroadPhaseLayerInterface;
JoltObjectVsBroadPhaseLayerFilter JoltPhysicsEnvironment::s_BroadPhaseFilter;
JoltObjectLayerPairFilter JoltPhysicsEnvironment::s_LayerPairFilter;

JoltPhysicsEnvironment::JoltPhysicsEnvironment()
	: m_ContactListener( m_PhysicsSystem )
{
	m_PerformanceParams.Defaults();

	m_PhysicsSystem.Init(
		kMaxBodies, kNumBodyMutexes, kMaxBodyPairs, kMaxContactConstraints,
		s_BroadPhaseLayerInterface, s_BroadPhaseFilter, s_LayerPairFilter);

	// A body activation listener gets notified when bodies activate and go to sleep
	// Note that this is called from a job so whatever you do here needs to be thread safe.
	// Registering one is entirely optional.
	//m_PhysicsSystem.SetBodyActivationListener( &vars.bodyActivationListener );

	// A contact listener gets notified when bodies (are about to) collide, and when they separate again.
	// Note that this is called from a job so whatever you do here needs to be thread safe.
	// Registering one is entirely optional.
	m_PhysicsSystem.SetContactListener( &m_ContactListener );
	m_PhysicsSystem.SetBodyActivationListener( &m_ActivationListener );

	m_PhysicsSystem.SetCombineFriction( []( const JPH::Body &inBody1, const JPH::SubShapeID &inSubShapeID1, const JPH::Body &inBody2, const JPH::SubShapeID &inSubShapeID2 ) -> float
	{
		return sqrt( inBody1.GetFriction() * inBody2.GetFriction() );
	} );

	// Source's values expect them to be multiplied.
	m_PhysicsSystem.SetCombineRestitution( []( const JPH::Body &inBody1, const JPH::SubShapeID& inSubShapeID1, const JPH::Body &inBody2, const JPH::SubShapeID& inSubShapeID2 ) -> float
	{
		return inBody1.GetRestitution() * inBody2.GetRestitution();
	} );

	// Set our linear cast member
	m_bUseLinearCast = vjolt_linearcast.GetBool();
	m_bUseEnhancedEdgeDetection = vjolt_enhanced_inactive_edge_detection.GetBool();
}

JoltPhysicsEnvironment::~JoltPhysicsEnvironment()
{
	// Clear any pending dead bodies.
	DeleteDeadObjects();

	// Clear out all our bodies.
	m_PhysicsSystem.GetBodies( m_CachedBodies );

	const int nCount = int ( m_CachedBodies.size() );
	for ( int i = 0; i < nCount; i++ )
	{
		JPH::Body *pBody = m_PhysicsSystem.GetBodyLockInterfaceNoLock().TryGetBody( m_CachedBodies[ i ] );
		JoltPhysicsObject *pObject = reinterpret_cast< JoltPhysicsObject * >( pBody->GetUserData() );
		RemoveBodyAndDeleteObject( pObject );
	}
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetDebugOverlay( CreateInterfaceFn debugOverlayFactory )
{
	m_pDebugOverlay = nullptr;
	if ( debugOverlayFactory )
	{
		m_pDebugOverlay = (IVJoltDebugOverlay *)debugOverlayFactory( VJOLT_DEBUG_OVERLAY_VERSION, nullptr );

		JoltPhysicsInterface::GetInstance().SetDebugOverlay( m_pDebugOverlay );
	}
}

IVPhysicsDebugOverlay *JoltPhysicsEnvironment::GetDebugOverlay()
{
	// Slart: For some reason this is part of the vphysics interface, nothing ever uses it
	// outside of vphysics and we shouldn't either, we want to be able to pick between the
	// full debugoverlay or the vphysics one based on a compile-time parameter
	return nullptr;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetGravity( const Vector &gravityVector )
{
	JPH::Vec3 gravity = SourceToJolt::Distance( gravityVector );
	m_PhysicsSystem.SetGravity( gravity );
}

void JoltPhysicsEnvironment::GetGravity( Vector *pGravityVector ) const
{
	VJoltAssert( pGravityVector );
	*pGravityVector = JoltToSource::Distance( m_PhysicsSystem.GetGravity() );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetAirDensity( float density )
{
	// Josh: This is linear damping there is also angular damping...
	// Slart: Maybe we should set both to this value
	m_flAirDensity = density;
}

float JoltPhysicsEnvironment::GetAirDensity() const
{
	return m_flAirDensity;
}

//-------------------------------------------------------------------------------------------------

static objectparams_t NormalizeObjectParams( objectparams_t* pParams )
{
	objectparams_t params = *pParams;
	params.mass = std::clamp( pParams->mass, VPHYSICS_MIN_MASS, VPHYSICS_MAX_MASS );

	return params;
}

//-------------------------------------------------------------------------------------------------

IPhysicsObject *JoltPhysicsEnvironment::CreatePolyObject( const CPhysCollide *pCollisionModel, int materialIndex, const Vector &position, const QAngle &angles, objectparams_t *pParams )
{
	objectparams_t params = NormalizeObjectParams( pParams );

	const JPH::Shape* pShape = pCollisionModel->ToShape();
	if ( params.massCenterOverride )
	{
		JPH::Vec3 massCenterOverride = SourceToJolt::Distance( *params.massCenterOverride );
		pShape = CreateCOMOverrideShape( pShape, massCenterOverride );
	}

	JPH::BodyCreationSettings settings( pShape, SourceToJolt::Distance( position ), SourceToJolt::Angle( angles ), JPH::EMotionType::Dynamic, Layers::MOVING );
	settings.mMassPropertiesOverride.mMass = params.mass;
	//settings.mMassPropertiesOverride.mInertia = JPH::Mat44::sIdentity() * params.inertia;
	settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia; // JPH::EOverrideMassProperties::MassAndInertiaProvided;

	if ( m_bUseLinearCast )
		settings.mMotionQuality = JPH::EMotionQuality::LinearCast;

	if ( m_bUseEnhancedEdgeDetection )
		settings.mEnhancedInternalEdgeRemoval = true;

	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	JPH::Body *pBody = bodyInterface.CreateBody( settings );
	bodyInterface.AddBody( pBody->GetID(), JPH::EActivation::DontActivate );

	return new JoltPhysicsObject( pBody, this, false, materialIndex, &params );
}

IPhysicsObject *JoltPhysicsEnvironment::CreatePolyObjectStatic( const CPhysCollide *pCollisionModel, int materialIndex, const Vector &position, const QAngle &angles, objectparams_t *pParams )
{
	objectparams_t params = NormalizeObjectParams( pParams );

	JPH::BodyCreationSettings settings( pCollisionModel->ToShape(), SourceToJolt::Distance( position ), SourceToJolt::Angle( angles ), JPH::EMotionType::Static, Layers::NON_MOVING_WORLD );

	if ( m_bUseLinearCast )
		settings.mMotionQuality = JPH::EMotionQuality::LinearCast;

	if ( m_bUseEnhancedEdgeDetection )
		settings.mEnhancedInternalEdgeRemoval = true;

	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	JPH::Body *pBody = bodyInterface.CreateBody( settings );
	bodyInterface.AddBody( pBody->GetID(), JPH::EActivation::DontActivate );

	return new JoltPhysicsObject( pBody, this, true, materialIndex, &params );
}

IPhysicsObject *JoltPhysicsEnvironment::CreateSphereObject( float radius, int materialIndex, const Vector &position, const QAngle &angles, objectparams_t *pParams, bool isStatic )
{
	objectparams_t params = NormalizeObjectParams( pParams );

	const JPH::Shape *pShape = new JPH::SphereShape( SourceToJolt::Distance( radius ) );
	if ( params.massCenterOverride )
	{
		JPH::Vec3 massCenterOverride = SourceToJolt::Distance( *params.massCenterOverride );
		pShape = CreateCOMOverrideShape( pShape, massCenterOverride );
	}

	JPH::EMotionType motionType = isStatic ? JPH::EMotionType::Static : JPH::EMotionType::Dynamic;
	JPH::ObjectLayer objectLayer = isStatic ? Layers::NON_MOVING_WORLD : Layers::MOVING;

	JPH::BodyCreationSettings settings( pShape, SourceToJolt::Distance( position ), SourceToJolt::Angle( angles ), motionType, objectLayer );

	if ( !isStatic )
	{
		if ( m_bUseLinearCast )
			settings.mMotionQuality = JPH::EMotionQuality::LinearCast;

		settings.mMassPropertiesOverride.mMass = params.mass;
		//settings.mMassPropertiesOverride.mInertia = JPH::Mat44::sIdentity() * params.inertia;
		settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;//JPH::EOverrideMassProperties::MassAndInertiaProvided;
	}

	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	JPH::Body *pBody = bodyInterface.CreateBody( settings );
	bodyInterface.AddBody( pBody->GetID(), JPH::EActivation::DontActivate );

	return new JoltPhysicsObject( pBody, this, isStatic, materialIndex, &params );
}

void JoltPhysicsEnvironment::DestroyObject( IPhysicsObject *pObject )
{
	if ( !pObject )
		return;

	JoltPhysicsObject *pJoltObject = static_cast<JoltPhysicsObject *>( pObject );

	if ( pJoltObject->GetCallbackFlags() & CALLBACK_MARKED_FOR_DELETE )
	{
		// Object deleted twice.
		VJoltAssertMsg( 0, "Object deleted twice.\n" );
		return;
	}

	pJoltObject->AddCallbackFlags( CALLBACK_MARKED_FOR_DELETE );

	// If we are simulating or the delete queue is enabled, add it to the delete queue.
	// Otherwise, just delete it now.
	if ( m_bSimulating || m_bEnableDeleteQueue )
		m_pDeadObjects.push_back( pJoltObject );
	else
		RemoveBodyAndDeleteObject( pJoltObject );
}

//-------------------------------------------------------------------------------------------------

IPhysicsFluidController *JoltPhysicsEnvironment::CreateFluidController( IPhysicsObject *pFluidObject, fluidparams_t *pParams )
{
	JoltPhysicsObject *pJoltObject = static_cast< JoltPhysicsObject * >( pFluidObject );
	JoltPhysicsFluidController *pFluidController = new JoltPhysicsFluidController( &m_PhysicsSystem, pJoltObject, pParams );
	m_pPhysicsControllers.push_back( pFluidController );
	return pFluidController;
}

void JoltPhysicsEnvironment::DestroyFluidController( IPhysicsFluidController *pFluidController )
{
	JoltPhysicsFluidController *pInternalFluidController = static_cast<JoltPhysicsFluidController *>( pFluidController );
	Erase( m_pPhysicsControllers, pInternalFluidController );
	delete pInternalFluidController;
}

//-------------------------------------------------------------------------------------------------

class JoltPhysicsSpring final : public IPhysicsSpring, public IJoltObjectDestroyedListener, public IJoltPhysicsController
{
public:
	JoltPhysicsSpring( JPH::PhysicsSystem *pPhysicsSystem, JoltPhysicsObject *pObjectStart, JoltPhysicsObject *pObjectEnd, springparams_t *pParams );
	JoltPhysicsSpring( JPH::PhysicsSystem *pPhysicsSystem, JoltPhysicsObject *pObjectStart, JoltPhysicsObject *pObjectEnd, JPH::DistanceConstraint *pConstraint, bool onlyStretch, float relativeDamping );
	~JoltPhysicsSpring() override;
	void SaveState( JPH::StateRecorder &recorder );
	void OnPreSimulate( float flDeltaTime ) override;
	bool HasRelativeDamping() const { return m_RelativeDamping > 0.0f; }

	void GetEndpoints( Vector *worldPositionStart, Vector *worldPositionEnd ) override;
	void SetSpringConstant( float flSpringConstant ) override;
	void SetSpringDamping( float flSpringDamping ) override;
	void SetSpringLength( float flSpringLength ) override;

	IPhysicsObject *GetStartObject() override;
	IPhysicsObject *GetEndObject() override;

	void OnJoltPhysicsObjectDestroyed( JoltPhysicsObject *pObject );

private:
	JPH::PhysicsSystem *m_pPhysicsSystem = nullptr;

	JoltPhysicsObject *m_pObjectStart = nullptr;
	JoltPhysicsObject *m_pObjectEnd = nullptr;

	JPH::DistanceConstraint *m_pConstraint = nullptr;
	bool m_OnlyStretch = false;
	float m_RelativeDamping = 0.0f;
};

//-------------------------------------------------------------------------------------------------

JoltPhysicsSpring::JoltPhysicsSpring( JPH::PhysicsSystem *pPhysicsSystem, JoltPhysicsObject *pObjectStart, JoltPhysicsObject *pObjectEnd, springparams_t *pParams )
	: m_pPhysicsSystem( pPhysicsSystem )
	, m_pObjectStart( pObjectStart )
	, m_pObjectEnd( pObjectEnd )
	, m_OnlyStretch( pParams->onlyStretch )
	, m_RelativeDamping( pParams->relativeDamping )
{
	JPH::Body *refBody = m_pObjectStart->GetBody();
	JPH::Body *attBody = m_pObjectEnd->GetBody();

	JPH::DistanceConstraintSettings settings;
	settings.mSpace = pParams->useLocalPositions ? JPH::EConstraintSpace::LocalToBodyCOM : JPH::EConstraintSpace::WorldSpace;
	settings.mPoint1 = SourceToJolt::Distance( pParams->startPosition );
	settings.mPoint2 = SourceToJolt::Distance( pParams->endPosition );
	settings.mMinDistance = m_OnlyStretch ? 0.0f : SourceToJolt::Distance( pParams->naturalLength );
	settings.mMaxDistance = SourceToJolt::Distance( pParams->naturalLength );

	settings.mLimitsSpringSettings.mMode = JPH::ESpringMode::StiffnessAndDamping;
	settings.mLimitsSpringSettings.mFrequency = pParams->constant;
	settings.mLimitsSpringSettings.mDamping = pParams->damping;

	m_pConstraint = static_cast< JPH::DistanceConstraint * >( settings.Create( *refBody, *attBody ) );
	m_pConstraint->SetEnabled( true );

	m_pPhysicsSystem->AddConstraint( m_pConstraint );

	m_pObjectStart->AddDestroyedListener( this );
	m_pObjectEnd->AddDestroyedListener( this );
}

JoltPhysicsSpring::JoltPhysicsSpring( JPH::PhysicsSystem *pPhysicsSystem, JoltPhysicsObject *pObjectStart, JoltPhysicsObject *pObjectEnd, JPH::DistanceConstraint *pConstraint, bool onlyStretch, float relativeDamping )
	: m_pPhysicsSystem( pPhysicsSystem ), m_pObjectStart( pObjectStart ), m_pObjectEnd( pObjectEnd ),
	  m_pConstraint( pConstraint ), m_OnlyStretch( onlyStretch ), m_RelativeDamping( relativeDamping )
{
	m_pPhysicsSystem->AddConstraint( m_pConstraint );
	m_pObjectStart->AddDestroyedListener( this );
	m_pObjectEnd->AddDestroyedListener( this );
}

void JoltPhysicsSpring::SaveState( JPH::StateRecorder &recorder )
{
	recorder.Write( m_RelativeDamping );
	recorder.Write( m_OnlyStretch );
	m_pConstraint->GetConstraintSettings()->SaveBinaryState( recorder );
	m_pConstraint->SaveState( recorder );
}

void JoltPhysicsSpring::OnPreSimulate( float )
{
	if ( !m_pConstraint || !m_pObjectStart || !m_pObjectEnd || !HasRelativeDamping() )
		return;
	JPH::Body *start = m_pObjectStart->GetBody();
	JPH::Body *end = m_pObjectEnd->GetBody();
	if ( !start->IsActive() && !end->IsActive() )
		return;
	const JPH::RVec3 point1 = start->GetCenterOfMassTransform() * m_pConstraint->GetConstraintToBody1Matrix().GetTranslation();
	const JPH::RVec3 point2 = end->GetCenterOfMassTransform() * m_pConstraint->GetConstraintToBody2Matrix().GetTranslation();
	if ( m_OnlyStretch && ( point2 - point1 ).Length() <= m_pConstraint->GetMaxDistance() )
		return;
	const JPH::Vec3 force = m_RelativeDamping * ( end->GetPointVelocity( point2 ) - start->GetPointVelocity( point1 ) );
	if ( force.IsNearZero() )
		return;
	JPH::BodyInterface &bodyInterface = m_pPhysicsSystem->GetBodyInterfaceNoLock();
	if ( start->IsDynamic() )
		bodyInterface.AddForce( start->GetID(), force, point1 );
	if ( end->IsDynamic() )
		bodyInterface.AddForce( end->GetID(), -force, point2 );
}

JoltPhysicsSpring::~JoltPhysicsSpring()
{
	if ( m_pObjectStart )
		m_pObjectStart->RemoveDestroyedListener( this );

	if ( m_pObjectEnd )
		m_pObjectEnd->RemoveDestroyedListener( this );

	if ( m_pConstraint )
		m_pPhysicsSystem->RemoveConstraint( m_pConstraint );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsSpring::GetEndpoints( Vector *worldPositionStart, Vector *worldPositionEnd )
{
	// The spring's attachment points: the distance constraint's points on each body, in world space.
	if ( worldPositionStart )
	{
		*worldPositionStart = m_pConstraint
			? JoltToSource::Distance( JPH::Vec3( m_pObjectStart->GetBody()->GetCenterOfMassTransform() * m_pConstraint->GetConstraintToBody1Matrix().GetTranslation() ) )
			: vec3_origin;
	}

	if ( worldPositionEnd )
	{
		*worldPositionEnd = m_pConstraint
			? JoltToSource::Distance( JPH::Vec3( m_pObjectEnd->GetBody()->GetCenterOfMassTransform() * m_pConstraint->GetConstraintToBody2Matrix().GetTranslation() ) )
			: vec3_origin;
	}
}

void JoltPhysicsSpring::SetSpringConstant( float flSpringConstant )
{
	if ( !m_pConstraint )
		return;

	m_pObjectStart->Wake();
	m_pObjectEnd->Wake();

	JPH::SpringSettings& springSettings = m_pConstraint->GetLimitsSpringSettings();
	springSettings.mStiffness = flSpringConstant;
}

void JoltPhysicsSpring::SetSpringDamping( float flSpringDamping )
{
	if ( !m_pConstraint )
		return;

	m_pObjectStart->Wake();
	m_pObjectEnd->Wake();

	JPH::SpringSettings& springSettings = m_pConstraint->GetLimitsSpringSettings();
	springSettings.mDamping = flSpringDamping;
}

void JoltPhysicsSpring::SetSpringLength( float flSpringLength )
{
	if ( !m_pConstraint )
		return;

	m_pObjectStart->Wake();
	m_pObjectEnd->Wake();

	float flLength = SourceToJolt::Distance( flSpringLength );
	m_pConstraint->SetDistance( m_OnlyStretch ? 0.0f : flLength, flLength );
}

//-------------------------------------------------------------------------------------------------

IPhysicsObject *JoltPhysicsSpring::GetStartObject()
{
	return m_pObjectStart;
}

IPhysicsObject *JoltPhysicsSpring::GetEndObject()
{
	return m_pObjectEnd;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsSpring::OnJoltPhysicsObjectDestroyed( JoltPhysicsObject *pObject )
{
	if ( pObject == m_pObjectStart )
		m_pObjectStart = nullptr;

	if ( pObject == m_pObjectEnd )
		m_pObjectEnd = nullptr;

	// Raphael: As soon as one of the physics objects / bodies get destroyed, 
	//          we need to remove the constraint or else it will crash on the next simulation.
	if ( m_pConstraint )
	{
		m_pPhysicsSystem->RemoveConstraint( m_pConstraint );
		m_pConstraint = nullptr;
	}
}

//-------------------------------------------------------------------------------------------------

IPhysicsSpring *JoltPhysicsEnvironment::CreateSpring( IPhysicsObject *pObjectStart, IPhysicsObject *pObjectEnd, springparams_t *pParams )
{
	JoltPhysicsObject *pJoltObjectStart = static_cast< JoltPhysicsObject *>( pObjectStart );
	JoltPhysicsObject *pJoltObjectEnd = static_cast< JoltPhysicsObject *>( pObjectEnd );

	auto *pSpring = new JoltPhysicsSpring( &m_PhysicsSystem, pJoltObjectStart, pJoltObjectEnd, pParams );
	if ( pSpring->HasRelativeDamping() )
		m_pPhysicsControllers.push_back( pSpring );
	return pSpring;
}

void JoltPhysicsEnvironment::DestroySpring( IPhysicsSpring *pSpring )
{
	JoltPhysicsSpring *pJoltSpring = static_cast< JoltPhysicsSpring * >( pSpring );
	Erase( m_pPhysicsControllers, static_cast< IJoltPhysicsController * >( pJoltSpring ) );
	delete pJoltSpring;
}

//-------------------------------------------------------------------------------------------------

IPhysicsConstraint *JoltPhysicsEnvironment::CreateRagdollConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_ragdollparams_t &ragdoll )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialiseRagdoll( pGroup, ragdoll );
	return pConstraint;
}

IPhysicsConstraint *JoltPhysicsEnvironment::CreateHingeConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_hingeparams_t &hinge )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialiseHinge( pGroup, hinge );
	return pConstraint;
}

IPhysicsConstraint *JoltPhysicsEnvironment::CreateFixedConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_fixedparams_t &fixed )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialiseFixed( pGroup, fixed );
	return pConstraint;
}

IPhysicsConstraint *JoltPhysicsEnvironment::CreateSlidingConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_slidingparams_t &sliding )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialiseSliding( pGroup, sliding );
	return pConstraint;
}

IPhysicsConstraint *JoltPhysicsEnvironment::CreateBallsocketConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_ballsocketparams_t &ballsocket )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialiseBallsocket( pGroup, ballsocket );
	return pConstraint;
}

IPhysicsConstraint *JoltPhysicsEnvironment::CreatePulleyConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_pulleyparams_t &pulley )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialisePulley( pGroup, pulley );
	return pConstraint;
}

IPhysicsConstraint *JoltPhysicsEnvironment::CreateLengthConstraint( IPhysicsObject *pReferenceObject, IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_lengthparams_t &length )
{
	JoltPhysicsConstraint *pConstraint = new JoltPhysicsConstraint( this, pReferenceObject, pAttachedObject );
	pConstraint->InitialiseLength( pGroup, length );
	return pConstraint;
}

void JoltPhysicsEnvironment::DestroyConstraint( IPhysicsConstraint *pConstraint )
{
	if ( !pConstraint )
		return;

	JoltPhysicsConstraint *pJoltConstraint = static_cast< JoltPhysicsConstraint * >( pConstraint );
	if ( m_bWakeObjectsOnConstraintDeletion )
	{
		IPhysicsObject *pObjectRef = pJoltConstraint->GetReferenceObject();
		if ( pObjectRef )
			pObjectRef->Wake();

		IPhysicsObject *pObjectAtt = pJoltConstraint->GetAttachedObject();
		if ( pObjectAtt )
			pObjectAtt->Wake();
	}

	// Suprisingly, the quick delete thing only affects whether we wake
	// constraints or not.
	// It does not affect whether it goes in the delete queue.
	if ( m_bSimulating )
	{
		pJoltConstraint->Deactivate();
		m_pDeadConstraints.push_back( pJoltConstraint );
	}
	else
	{
		delete pJoltConstraint;
	}
}

//-------------------------------------------------------------------------------------------------

IPhysicsConstraintGroup *JoltPhysicsEnvironment::CreateConstraintGroup( const constraint_groupparams_t &groupParams )
{
	auto *pGroup = new JoltPhysicsConstraintGroup( this );
	pGroup->SetErrorParams( groupParams );
	m_pPhysicsControllers.push_back( pGroup );
	return pGroup;
}

void JoltPhysicsEnvironment::DestroyConstraintGroup( IPhysicsConstraintGroup *pGroup )
{
	auto *pJoltGroup = static_cast< JoltPhysicsConstraintGroup * >( pGroup );
	Erase( m_pPhysicsControllers, static_cast< IJoltPhysicsController * >( pJoltGroup ) );
	delete pJoltGroup;
}

//-------------------------------------------------------------------------------------------------

IPhysicsShadowController *JoltPhysicsEnvironment::CreateShadowController( IPhysicsObject *pObject, bool allowTranslation, bool allowRotation )
{
	JoltPhysicsShadowController *pController = new JoltPhysicsShadowController( static_cast<JoltPhysicsObject *>( pObject ), allowTranslation, allowRotation );
	m_pPhysicsControllers.push_back( pController );
	return pController;
}

void JoltPhysicsEnvironment::DestroyShadowController( IPhysicsShadowController *pShadowController )
{
	JoltPhysicsShadowController *pController = static_cast< JoltPhysicsShadowController * >( pShadowController );
	Erase( m_pPhysicsControllers, pController );
	delete pController;
}

//-------------------------------------------------------------------------------------------------

IPhysicsPlayerController *JoltPhysicsEnvironment::CreatePlayerController( IPhysicsObject *pObject )
{
	JoltPhysicsPlayerController *pController = new JoltPhysicsPlayerController( static_cast<JoltPhysicsObject *>( pObject ) );
	m_pPhysicsControllers.push_back( pController );
	return pController;
}

void JoltPhysicsEnvironment::DestroyPlayerController( IPhysicsPlayerController *pPlayerController )
{
	JoltPhysicsPlayerController *pController = static_cast< JoltPhysicsPlayerController * >( pPlayerController );
	Erase( m_pPhysicsControllers, pController );
	delete pController;
}

//-------------------------------------------------------------------------------------------------

IPhysicsMotionController *JoltPhysicsEnvironment::CreateMotionController( IMotionEvent *pHandler )
{
	JoltPhysicsMotionController *pController = new JoltPhysicsMotionController( pHandler );
	m_pPhysicsControllers.push_back( pController );
	return pController;
}

void JoltPhysicsEnvironment::DestroyMotionController( IPhysicsMotionController *pController )
{
	JoltPhysicsMotionController *pJoltController = static_cast< JoltPhysicsMotionController * >( pController );
	Erase( m_pPhysicsControllers, pJoltController );
	delete pJoltController;
}

//-------------------------------------------------------------------------------------------------

IPhysicsVehicleController *JoltPhysicsEnvironment::CreateVehicleController( IPhysicsObject *pVehicleBodyObject, const vehicleparams_t &params, unsigned int nVehicleType, IPhysicsGameTrace *pGameTrace )
{
	JoltPhysicsObject *pJoltCarBodyObject = static_cast< JoltPhysicsObject * >( pVehicleBodyObject );

	JoltPhysicsVehicleController *pController = new JoltPhysicsVehicleController( this, &m_PhysicsSystem, pJoltCarBodyObject, params, nVehicleType, pGameTrace );
	m_pPhysicsControllers.push_back( pController );
	return pController;
}

void JoltPhysicsEnvironment::DestroyVehicleController( IPhysicsVehicleController *pVehicleController )
{
	JoltPhysicsVehicleController *pJoltController = static_cast<JoltPhysicsVehicleController *>( pVehicleController );
	Erase( m_pPhysicsControllers, pJoltController );
	delete pJoltController;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetCollisionSolver( IPhysicsCollisionSolver *pSolver )
{
	m_ContactListener.SetGameSolver( pSolver );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::Simulate( float deltaTime )
{
	// Handle pausing the game...
	if ( deltaTime == 0.0f )
		return;

	{
		JPH::PhysicsSettings settings = m_PhysicsSystem.GetPhysicsSettings();
		settings.mBaumgarte = vjolt_baumgarte_factor.GetFloat(); // 0.2 def
		settings.mNumVelocitySteps = vjolt_velocity_steps.GetInt();
		settings.mNumPositionSteps = vjolt_position_steps.GetInt();
		settings.mDeterministicSimulation = vjolt_deterministic.GetBool();
		m_PhysicsSystem.SetPhysicsSettings( settings );
	}

	// Grab our shared assets from the interface
	JPH::TempAllocator *tempAllocator = JoltPhysicsInterface::GetInstance().GetTempAllocator();
	JPH::JobSystem *jobSystem = JoltPhysicsInterface::GetInstance().GetJobSystem();

	// Clear any dead objects before running the simulation.
	DeleteDeadObjects();

	HandleDebugDumpingEnvironment( VJOLT_RETURN_ADDRESS() );

	// Funnily enough, VPhysics calls this BEFORE
	// doing the simulation...
	m_ContactListener.PostSimulationFrame();

	m_bSimulating = true;
	m_ContactListener.CheckPenetrations( deltaTime );

	// Run pre-simulation controllers
	for ( IJoltPhysicsController *pController : m_pPhysicsControllers )
		pController->OnPreSimulate( deltaTime );

	const int nCollisionSubSteps = vjolt_substeps.GetInt();

	// Objects using the alternate gravity (client ragdolls) get the difference to the normal gravity.
	if ( m_bHasAlternateGravity )
	{
		const JPH::Vec3 vDelta = ( SourceToJolt::Distance( m_vecAlternateGravity ) - m_PhysicsSystem.GetGravity() ) * deltaTime;
		const JPH::BodyLockInterfaceNoLock &bodyLock = m_PhysicsSystem.GetBodyLockInterfaceNoLock();
		const JPH::BodyID *pBodies = m_PhysicsSystem.GetActiveBodiesUnsafe( JPH::EBodyType::RigidBody );
		const uint32 uBodies = m_PhysicsSystem.GetNumActiveBodies( JPH::EBodyType::RigidBody );
		for ( uint32 i = 0; i < uBodies; i++ )
		{
			JPH::Body *pBody = bodyLock.TryGetBody( pBodies[ i ] );
			if ( !pBody || pBody->IsStatic() )
				continue;
			JoltPhysicsObject *pObject = reinterpret_cast< JoltPhysicsObject * >( pBody->GetUserData() );
			if ( !pObject || !pObject->UsesAlternateGravity() || pBody->GetMotionProperties()->GetGravityFactor() == 0.0f )
				continue;
			pBody->SetLinearVelocity( pBody->GetLinearVelocity() + vDelta );
		}
	}

	// If we haven't already, optimize the broadphase, currently this can only happen once per-environment
	if ( !m_bOptimizedBroadPhase )
	{
		m_PhysicsSystem.OptimizeBroadPhase();
		m_bOptimizedBroadPhase = true;

		if ( vjolt_initial_simulation.GetBool() )
		{
			// Do an initial simulation to settle objects down.
			static constexpr float InitialIterationTimescale = 1.0f / 60.0f;
			static constexpr int MaxInitialIterations = 1024;
			static constexpr int InitialSubSteps = 4;

			int nIterCount = 0;
			while ( m_PhysicsSystem.GetNumActiveBodies( JPH::EBodyType::RigidBody ) && nIterCount < MaxInitialIterations )
			{
				m_PhysicsSystem.Update( InitialIterationTimescale, InitialSubSteps, tempAllocator, jobSystem );
				nIterCount++;
			}
		}
		else
		{
			// Move things around!
			m_PhysicsSystem.Update( deltaTime, nCollisionSubSteps, tempAllocator, jobSystem );
		}
	}
	else
	{
		// Move things around!
		m_PhysicsSystem.Update( deltaTime, nCollisionSubSteps, tempAllocator, jobSystem );
	}
	m_ContactListener.FlushCallbacks();
	m_ActivationListener.Flush( m_pObjectEvents );
	m_flSimulationTime += deltaTime;

	const JPH::BodyID *pActiveBodies = m_PhysicsSystem.GetActiveBodiesUnsafe( JPH::EBodyType::RigidBody );
	uint32_t uActiveBodies = m_PhysicsSystem.GetNumActiveBodies( JPH::EBodyType::RigidBody );
	for ( uint32_t i = 0; i < uActiveBodies; i++ )
	{
		JPH::Body* pBody = m_PhysicsSystem.GetBodyLockInterfaceNoLock().TryGetBody( pActiveBodies[i] );
		reinterpret_cast< JoltPhysicsObject* >( pBody->GetUserData() )->PostSimulation( deltaTime );
	}

	// Run post-simulation controllers
	for ( IJoltPhysicsController *pController : m_pPhysicsControllers )
		pController->OnPostSimulate( deltaTime );

	m_bSimulating = false;

	// If the delete queue is disabled, we only added to it during the simulation
	// ie. callbacks etc. So flush that now.
	if ( !m_bEnableDeleteQueue )
		DeleteDeadObjects();

#ifdef JPH_DEBUG_RENDERER
	JoltPhysicsDebugRenderer::GetInstance().RenderPhysicsSystem( m_PhysicsSystem );
#endif
}

bool JoltPhysicsEnvironment::IsInSimulation() const
{
	return m_bSimulating;
}

//-------------------------------------------------------------------------------------------------

float JoltPhysicsEnvironment::GetSimulationTimestep() const
{
	return m_flStepTime;
}

void JoltPhysicsEnvironment::SetSimulationTimestep( float timestep )
{
	m_flStepTime = timestep;
}

//-------------------------------------------------------------------------------------------------

float JoltPhysicsEnvironment::GetSimulationTime() const
{
	return m_flSimulationTime;
}

void JoltPhysicsEnvironment::ResetSimulationClock()
{
	m_flSimulationTime = 0.0f;
}

float JoltPhysicsEnvironment::GetNextFrameTime() const
{
	return m_flSimulationTime + m_flStepTime;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetCollisionEventHandler( IPhysicsCollisionEvent *pCollisionEvents )
{
	m_ContactListener.SetGameListener( pCollisionEvents );
}

void JoltPhysicsEnvironment::SetObjectEventHandler( IPhysicsObjectEvent *pObjectEvents )
{
	m_pObjectEvents = pObjectEvents;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::JoltBodyActivationListener::Flush( IPhysicsObjectEvent *pHandler )
{
	std::vector< std::pair< JoltPhysicsObject *, bool > > events;
	{
		std::unique_lock lock( m_Lock );
		events.swap( m_Events );
	}

	if ( !pHandler )
		return;

	for ( const auto &event : events )
	{
		JoltPhysicsObject *pObject = event.first;
		if ( pObject->GetCallbackFlags() & CALLBACK_MARKED_FOR_DELETE )
			continue;

		if ( event.second )
			pHandler->ObjectWake( pObject );
		else
			pHandler->ObjectSleep( pObject );
	}
}

void JoltPhysicsEnvironment::JoltBodyActivationListener::Purge( const JoltPhysicsObject *pObject )
{
	std::unique_lock lock( m_Lock );
	m_Events.erase( std::remove_if( m_Events.begin(), m_Events.end(),
		[ pObject ]( const std::pair< JoltPhysicsObject *, bool > &event ) { return event.first == pObject; } ), m_Events.end() );
}

void JoltPhysicsEnvironment::SetConstraintEventHandler( IPhysicsConstraintEvent *pConstraintEvents )
{
	m_pConstraintListener = pConstraintEvents;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetQuickDelete( bool bQuick )
{
	// Josh:
	// What a weird function, all this does is determine whether
	// to wake objects when the constraint gets deleted or not.
	m_bWakeObjectsOnConstraintDeletion = !bQuick;
}

//-------------------------------------------------------------------------------------------------

// GetActiveObjectCount and GetActiveObjects are always called in pairs
// and outside of the simulation.
//
// If there is a weird case where this is different (GMod lua on collision callbacks maybe?).
// Uncomment the locking code below.

int JoltPhysicsEnvironment::GetActiveObjectCount() const
{
	if ( !m_bActiveObjectCountFirst )
	{
		m_PhysicsSystem.GetActiveBodies( JPH::EBodyType::RigidBody, m_CachedActiveBodies );
		// Append any dirty static bodies we need the game side transforms
		// to be updated for.
		m_CachedActiveBodies.insert( m_CachedActiveBodies.end(), m_DirtyStaticBodies.begin(), m_DirtyStaticBodies.end() );
	}
	else
	{
		// If this is the first call, then some objects may have become
		// asleep from the initial simulation have their visuals not match where they are.
		m_PhysicsSystem.GetBodies( m_CachedActiveBodies );
		m_bActiveObjectCountFirst = false;
	}

	m_DirtyStaticBodies.clear();

	return int( m_CachedActiveBodies.size() );
}

void JoltPhysicsEnvironment::GetActiveObjects( IPhysicsObject **pOutputObjectList ) const
{
	const int nCount = int ( m_CachedActiveBodies.size() );
	for ( int i = 0; i < nCount; i++ )
	{
		JPH::Body *pBody = m_PhysicsSystem.GetBodyLockInterfaceNoLock().TryGetBody( m_CachedActiveBodies[ i ] );
		pOutputObjectList[ i ] = reinterpret_cast<IPhysicsObject *>( pBody->GetUserData() );
	}
}

const IPhysicsObject **JoltPhysicsEnvironment::GetObjectList( int *pOutputObjectCount ) const
{
	m_PhysicsSystem.GetBodies( m_CachedBodies );

	const int nCount = int ( m_CachedBodies.size() );

	if ( pOutputObjectCount )
		*pOutputObjectCount = nCount;

	m_CachedObjects.resize( nCount );
	for ( int i = 0; i < nCount; i++ )
	{
		JPH::Body *pBody = m_PhysicsSystem.GetBodyLockInterfaceNoLock().TryGetBody( m_CachedBodies[ i ] );
		m_CachedObjects[ i ] = reinterpret_cast< IPhysicsObject * >( pBody->GetUserData() );
	}

	return m_CachedObjects.data();
}

bool JoltPhysicsEnvironment::TransferObject( IPhysicsObject *pObject, IPhysicsEnvironment *pDestinationEnvironment )
{
	JoltPhysicsObject *pJoltObject = static_cast< JoltPhysicsObject * >( pObject );
	JoltPhysicsEnvironment *pJoltEnv = static_cast< JoltPhysicsEnvironment * >( pDestinationEnvironment );

	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	bodyInterface.RemoveBody( pJoltObject->GetBodyID() );

	pJoltEnv->ObjectTransferHandOver( pJoltObject );
	pJoltObject->UpdateEnvironment( pJoltEnv );

	return true;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::CleanupDeleteList()
{
	DeleteDeadObjects();
}

void JoltPhysicsEnvironment::EnableDeleteQueue( bool enable )
{
	m_bEnableDeleteQueue = enable;
}

//-------------------------------------------------------------------------------------------------

class JoltStateRecorderSave final : public JPH::StateRecorder
{
public:
	JoltStateRecorderSave( ISave *pSave )
		: m_pSave( pSave )
	{
	}

	JoltStateRecorderSave( IRestore *pRestore )
		: m_pRestore( pRestore )
	{
	}

	void WriteBytes( const void* inData, size_t inNumBytes ) override
	{
		m_pSave->WriteData( reinterpret_cast< const char * >( inData ), int( inNumBytes ) );
	}

	void ReadBytes( void* outData, size_t inNumBytes ) override
	{
        if ( inNumBytes > INT_MAX || m_bFailed )
        {
            m_bFailed = true;
            return;
        }
        m_bFailed = m_pRestore->ReadData( reinterpret_cast<char *>( outData ), int( inNumBytes ), 0 ) != int( inNumBytes );
	}

	bool IsEOF()	const override	{ return false; }
	bool IsFailed()	const override	{ return m_bFailed; }

private:
    bool m_bFailed = false;
	union
	{
		ISave		*m_pSave;
		IRestore	*m_pRestore;
	};
};

bool JoltPhysicsEnvironment::Save( const physsaveparams_t &params )
{
	JoltStateRecorderSave recorder( params.pSave );

	switch ( params.type )
	{
		default:
		case PIID_UNKNOWN:
			Log_Warning( LOG_VJolt, "Saving PIID_UNKNOWN is unsupported right now.\n" );
			return false;
		case PIID_IPHYSICSOBJECT:
		{
			JoltPhysicsObject *pObject = reinterpret_cast< JoltPhysicsObject * >( params.pObject );
			JPH::BodyCreationSettings bodyCreationSettings = pObject->GetBody()->GetBodyCreationSettings();

			recorder.Write( kPhysicsRecordMarker );
			recorder.Write( kObjectRecordVersion );
			recorder.Write( reinterpret_cast<uintptr_t>( pObject ) );
			bodyCreationSettings.SaveBinaryState( recorder );
			pObject->SaveObjectState( recorder );
			return true;
		}
		case PIID_IPHYSICSFLUIDCONTROLLER:
			// This just returns false in regular VPhysics.
			return false;
		case PIID_IPHYSICSSPRING:
		{
			auto *pSpring = static_cast< JoltPhysicsSpring * >( params.pObject );
			if ( !pSpring->GetStartObject() || !pSpring->GetEndObject() )
				return false;
			recorder.Write( kPhysicsRecordMarker );
			recorder.Write( uint32( 2 ) );
			recorder.Write( reinterpret_cast< uintp >( pSpring ) );
			recorder.Write( reinterpret_cast< uintp >( pSpring->GetStartObject() ) );
			recorder.Write( reinterpret_cast< uintp >( pSpring->GetEndObject() ) );
			pSpring->SaveState( recorder );
			return true;
		}
		case PIID_IPHYSICSCONSTRAINTGROUP:
		{
			auto *pGroup = static_cast< IPhysicsConstraintGroup * >( params.pObject );
			constraint_groupparams_t groupParams;
			pGroup->GetErrorParams( &groupParams );
			recorder.Write( kPhysicsRecordMarker );
			recorder.Write( kPhysicsRecordVersion );
			recorder.Write( reinterpret_cast< uintp >( pGroup ) );
			recorder.Write( groupParams.additionalIterations );
			recorder.Write( groupParams.minErrorTicks );
			recorder.Write( groupParams.errorTolerance );
			return true;
		}
		case PIID_IPHYSICSCONSTRAINT:
		{
			JoltPhysicsConstraint *pConstraint = reinterpret_cast< JoltPhysicsConstraint * >( params.pObject );
			JoltPhysicsObject *pRefObject = reinterpret_cast< JoltPhysicsObject * >( pConstraint->GetReferenceObject() );
			JoltPhysicsObject *pAttObject = reinterpret_cast< JoltPhysicsObject * >( pConstraint->GetAttachedObject() );
			if ( !pRefObject || !pAttObject )
				return false;

			recorder.Write( kPhysicsRecordMarker );
			recorder.Write( kPhysicsRecordVersion );
			recorder.Write( reinterpret_cast<uintptr_t>( pConstraint ) );
			recorder.Write( reinterpret_cast<uintptr_t>( pRefObject ) );
			recorder.Write( reinterpret_cast<uintptr_t>( pAttObject ) );
			recorder.Write( reinterpret_cast< uintp >( pConstraint->GetGroup() ) );
			pConstraint->SaveConstraintSettings( recorder );
			return true;
		}
		case PIID_IPHYSICSSHADOWCONTROLLER:
		{
			auto *pController = static_cast< JoltPhysicsShadowController * >( params.pObject );
			if ( !pController || !pController->GetObject() )
				return false;
			recorder.Write( kPhysicsRecordMarker );
			recorder.Write( kPhysicsRecordVersion );
			recorder.Write( reinterpret_cast< uintp >( pController ) );
			recorder.Write( reinterpret_cast< uintp >( pController->GetObject() ) );
			pController->SaveState( recorder );
			return true;
		}
		case PIID_IPHYSICSPLAYERCONTROLLER:
			// This just returns false in regular VPhysics.
			return false;
		case PIID_IPHYSICSMOTIONCONTROLLER:
		{
			auto *pController = static_cast< IPhysicsMotionController * >( params.pObject );
			const int count = pController->CountObjects();
			if ( count < 0 || count > int( kMaxBodies ) )
				return false;
			std::vector< IPhysicsObject * > objects( count );
			pController->GetObjects( objects.data() );
			recorder.Write( uint32( 1 ) );
			recorder.Write( reinterpret_cast< uintp >( pController ) );
			recorder.Write( count );
			for ( IPhysicsObject *pObject : objects )
				recorder.Write( reinterpret_cast< uintp >( pObject ) );
			return true;
		}
		case PIID_IPHYSICSVEHICLECONTROLLER:
			Log_Warning( LOG_VJolt, "Saving PIID_IPHYSICSVEHICLECONTROLLER is unsupported right now.\n" );
			return false;
		case PIID_IPHYSICSGAMETRACE:
			Log_Warning( LOG_VJolt, "Saving PIID_IPHYSICSGAMETRACE is unsupported right now.\n" );
			return false;
	}
}

void JoltPhysicsEnvironment::PreRestore( const physprerestoreparams_t &params )
{
	m_SaveRestorePointerMap.clear();

	for ( int i = 0; i < params.recreatedObjectCount; i++ )
		AddPhysicsSaveRestorePointer(
			reinterpret_cast< uintp >( params.recreatedObjectList[ i ].pOldObject ),
			params.recreatedObjectList[ i ].pNewObject );
}

bool JoltPhysicsEnvironment::Restore( const physrestoreparams_t &params )
{
	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	JoltStateRecorderSave recorder( params.pRestore );

	switch ( params.type )
	{
		default:
		case PIID_UNKNOWN:
			Log_Warning( LOG_VJolt, "Restoring PIID_UNKNOWN is unsupported right now.\n" );
			return false;
		case PIID_IPHYSICSOBJECT:
		{
            *params.ppObject = nullptr;
			const JPH::Shape* pShape = params.pCollisionModel->ToShape();
			JPH::BodyCreationSettings bodyCreationSettings;
			uintp originalPtr;
			uint32 stateVersion;
			if ( !ReadPhysicsRecordHeader( recorder, originalPtr, stateVersion, kObjectRecordVersion ) )
				return false;
			bodyCreationSettings.RestoreBinaryState( recorder );
            if ( recorder.IsFailed() ) return false;
			bodyCreationSettings.SetShape( pShape );
			JPH::Body *pBody = bodyInterface.CreateBody( bodyCreationSettings );
			bodyInterface.AddBody( pBody->GetID(), JPH::EActivation::DontActivate );
			JoltPhysicsObject *pJoltObject = new JoltPhysicsObject( pBody, this, params.pGameData, recorder, stateVersion );
            if ( recorder.IsFailed() )
            {
                DestroyObject( pJoltObject );
                return false;
            }

			*params.ppObject = reinterpret_cast< void * >( pJoltObject );
			AddPhysicsSaveRestorePointer( originalPtr, pJoltObject );
			return true;
		}
		case PIID_IPHYSICSFLUIDCONTROLLER:
			// Given saving this just returns false, this should never happen.
			Log_Warning( LOG_VJolt, "Restoring PIID_IPHYSICSFLUIDCONTROLLER is unsupported right now.\n" );
			return false;
		case PIID_IPHYSICSSPRING:
		{
			*params.ppObject = nullptr;
			uintp originalPtr = 0, startPtr = 0, endPtr = 0;
			uint32 version;
			bool onlyStretch = false;
			float relativeDamping = 0.0f;
			if ( !ReadPhysicsRecordHeader( recorder, originalPtr, version, 2 ) || version < 1 )
				return false;
			recorder.Read( startPtr );
			recorder.Read( endPtr );
			if ( version >= 2 )
				recorder.Read( relativeDamping );
			if ( !std::isfinite( relativeDamping ) || relativeDamping < 0.0f )
				return false;
			recorder.Read( onlyStretch );
			if ( recorder.IsFailed() ) return false;
			auto result = JPH::ConstraintSettings::sRestoreFromBinaryState( recorder );
			if ( result.HasError() )
				return false;
			auto *pStart = LookupPhysicsSaveRestorePointer< JoltPhysicsObject >( startPtr );
			auto *pEnd = LookupPhysicsSaveRestorePointer< JoltPhysicsObject >( endPtr );
			if ( !pStart || !pEnd )
				return false;
			const auto *pSettings = static_cast< const JPH::TwoBodyConstraintSettings * >( result.Get().GetPtr() );
			JPH::Ref< JPH::TwoBodyConstraint > pConstraint = bodyInterface.CreateConstraint( pSettings, pStart->GetBodyID(), pEnd->GetBodyID() );
			if ( !pConstraint || pConstraint->GetSubType() != JPH::EConstraintSubType::Distance )
				return false;
			pConstraint->RestoreState( recorder );
			if ( recorder.IsFailed() ) return false;
			auto *pSpring = new JoltPhysicsSpring( &m_PhysicsSystem, pStart, pEnd,
				static_cast< JPH::DistanceConstraint * >( pConstraint.GetPtr() ), onlyStretch, relativeDamping );
			if ( pSpring->HasRelativeDamping() )
				m_pPhysicsControllers.push_back( pSpring );
			*params.ppObject = pSpring;
			AddPhysicsSaveRestorePointer( originalPtr, pSpring );
			return true;
		}
		case PIID_IPHYSICSCONSTRAINTGROUP:
		{
			*params.ppObject = nullptr;
			uintp originalPtr;
			uint32 version;
			if ( !ReadPhysicsRecordHeader( recorder, originalPtr, version ) || version != 1 )
				return false;
			constraint_groupparams_t groupParams = {};
			recorder.Read( groupParams.additionalIterations );
			recorder.Read( groupParams.minErrorTicks );
			recorder.Read( groupParams.errorTolerance );
			if ( recorder.IsFailed() )
				return false;
			IPhysicsConstraintGroup *pGroup = CreateConstraintGroup( groupParams );
			*params.ppObject = pGroup;
			AddPhysicsSaveRestorePointer( originalPtr, pGroup );
			return true;
		}
		case PIID_IPHYSICSCONSTRAINT:
		{
			*params.ppObject = nullptr;
			uintp constraintPtr = 0, refObjectPtr = 0, attObjectPtr = 0, groupPtr = 0;
			uint32 version;
			constraintType_t type;

			if ( !ReadPhysicsRecordHeader( recorder, constraintPtr, version ) )
				return false;
			recorder.Read( refObjectPtr );
			recorder.Read( attObjectPtr );
			if ( version >= 1 )
				recorder.Read( groupPtr );
			
			recorder.Read( type );
			if ( recorder.IsFailed() ) return false;
			JPH::ConstraintSettings::ConstraintResult result = JPH::ConstraintSettings::sRestoreFromBinaryState( recorder );

			if ( result.HasError() )
			{
				Log_Warning( LOG_VJolt, "Error restoring constraint: %s.\n", result.GetError().c_str() );
				return false;
			}

			JoltPhysicsObject* pRefObject = LookupPhysicsSaveRestorePointer< JoltPhysicsObject >( refObjectPtr );
			JoltPhysicsObject* pAttObject = LookupPhysicsSaveRestorePointer< JoltPhysicsObject >( attObjectPtr );
			auto *pGroup = LookupPhysicsSaveRestorePointer< JoltPhysicsConstraintGroup >( groupPtr );
			if ( !pRefObject || !pAttObject || ( groupPtr && !pGroup ) )
				return false;

			const JPH::TwoBodyConstraintSettings *pSettings = static_cast< const JPH::TwoBodyConstraintSettings * >( result.Get().GetPtr() );
			JPH::Ref< JPH::Constraint > pConstraint = bodyInterface.CreateConstraint( pSettings, pRefObject->GetBodyID(), pAttObject->GetBodyID() );
			if ( !pConstraint ) return false;
			pConstraint->RestoreState( recorder );
			if ( recorder.IsFailed() ) return false;
			m_PhysicsSystem.AddConstraint( pConstraint );
			JoltPhysicsConstraint* pJoltConstraint = new JoltPhysicsConstraint( this, pRefObject, pAttObject, type, pConstraint, params.pGameData );
			pJoltConstraint->SetGroup( pGroup );
			*params.ppObject = reinterpret_cast<void*>( pJoltConstraint );
			AddPhysicsSaveRestorePointer( constraintPtr, pJoltConstraint );
			return true;
		}
		case PIID_IPHYSICSSHADOWCONTROLLER:
		{
			*params.ppObject = nullptr;
			uintp originalPtr = 0, objectPtr = 0;
			uint32 version = 0;
			if ( !ReadPhysicsRecordHeader( recorder, originalPtr, version ) || version != 1 )
				return false;
			recorder.Read( objectPtr );
			auto *pObject = LookupPhysicsSaveRestorePointer< JoltPhysicsObject >( objectPtr );
			if ( !pObject || static_cast< JPH::StreamIn & >( recorder ).IsFailed() )
				return false;
			auto *pController = static_cast< JoltPhysicsShadowController * >( pObject->GetShadowController() );
			const bool ownedByObject = pController != nullptr;
			if ( !pController )
				pController = static_cast< JoltPhysicsShadowController * >( CreateShadowController( pObject, false, false ) );
			pController->RestoreState( recorder );
			if ( static_cast< JPH::StreamIn & >( recorder ).IsFailed() )
			{
				if ( !ownedByObject ) DestroyShadowController( pController );
				return false;
			}
			*params.ppObject = pController;
			AddPhysicsSaveRestorePointer( originalPtr, pController );
			return true;
		}
		case PIID_IPHYSICSPLAYERCONTROLLER:
			// Given saving this just returns false, this should never happen.
			Log_Warning( LOG_VJolt, "Restoring PIID_IPHYSICSPLAYERCONTROLLER is unsupported right now.\n" );
			return false;
		case PIID_IPHYSICSMOTIONCONTROLLER:
		{
			*params.ppObject = nullptr;
			uint32 version = 0;
			uintp originalPtr = 0;
			int count = 0;
			auto read = [&]( auto &value ) {
				return params.pRestore->ReadData( reinterpret_cast< char * >( &value ), sizeof( value ), 0 ) == sizeof( value );
			};
			if ( !read( version ) || version != 1 || !read( originalPtr ) || !originalPtr ||
				 !read( count ) || count < 0 || count > int( kMaxBodies ) )
				return false;
			std::vector< uintp > objectIds( count );
			for ( uintp &id : objectIds )
				if ( !read( id ) )
					return false;

			// Objects are restored before controllers. The game restores the event handler.
			IPhysicsMotionController *pController = CreateMotionController( nullptr );
			for ( uintp id : objectIds )
				if ( auto *pObject = LookupPhysicsSaveRestorePointer< IPhysicsObject >( id ) )
					pController->AttachObject( pObject, false );
			*params.ppObject = pController;
			AddPhysicsSaveRestorePointer( originalPtr, pController );
			return true;
		}
		case PIID_IPHYSICSVEHICLECONTROLLER:
			Log_Warning( LOG_VJolt, "Restoring PIID_IPHYSICSVEHICLECONTROLLER is unsupported right now.\n" );
			return false;
		case PIID_IPHYSICSGAMETRACE:
			Log_Warning( LOG_VJolt, "Restoring PIID_IPHYSICSGAMETRACE is unsupported right now.\n" );
			return false;
	}
}

void JoltPhysicsEnvironment::PostRestore()
{
	m_SaveRestorePointerMap.clear();
}

//-------------------------------------------------------------------------------------------------

bool JoltPhysicsEnvironment::IsCollisionModelUsed( CPhysCollide *pCollide ) const
{
	// Josh: This is only used in debug code.
	return false;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::TraceRay( const Ray_t &ray, unsigned int fMask, IPhysicsTraceFilter *pTraceFilter, trace_t *pTrace )
{
	// Josh: This does nothing in regular vphysics.
}

void JoltPhysicsEnvironment::SweepCollideable( const CPhysCollide *pCollide, const Vector &vecAbsStart, const Vector &vecAbsEnd,
	const QAngle &vecAngles, unsigned int fMask, IPhysicsTraceFilter *pTraceFilter, trace_t *pTrace )
{
	// Josh: This does nothing in regular vphysics.
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::GetPerformanceSettings( physics_performanceparams_t *pOutput ) const
{
	if ( pOutput )
		*pOutput = m_PerformanceParams;
}

void JoltPhysicsEnvironment::SetPerformanceSettings( const physics_performanceparams_t *pSettings )
{
	if ( pSettings )
	{
		m_PerformanceParams = *pSettings;

		// Normalize these values to match VPhysics behaviour.
		m_PerformanceParams.minFrictionMass = std::clamp( m_PerformanceParams.minFrictionMass, 1.0f, VPHYSICS_MAX_MASS );
		m_PerformanceParams.maxFrictionMass = std::clamp( m_PerformanceParams.maxFrictionMass, 1.0f, VPHYSICS_MAX_MASS );
	}
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::ReadStats( physics_stats_t *pOutput )
{
	Log_Stub( LOG_VJolt );
}

void JoltPhysicsEnvironment::ClearStats()
{
	Log_Stub( LOG_VJolt );
}

//-------------------------------------------------------------------------------------------------

// StateRecorder implementation that gathers the size required to save a body's state
class VJoltStateSizeRecorder final : public JPH::StateRecorder
{
public:
	// StreamIn
	void ReadBytes( void *outData, size_t inNumBytes ) override {}
	bool IsEOF() const override { return false; }

	// StreamOut
	void WriteBytes( const void *inData, size_t inNumBytes )
	{
		saveSize += inNumBytes;
	}

	// Both
	bool IsFailed() const override { return false; }

public:
	size_t saveSize = 0;
};

unsigned int JoltPhysicsEnvironment::GetObjectSerializeSize( IPhysicsObject *pObject ) const
{
	JoltPhysicsObject *pJoltObject = static_cast<JoltPhysicsObject *>( pObject );
	const JPH::Body *pBody = pJoltObject->GetBody();

	VJoltStateSizeRecorder recorder;

	recorder.Write( kPhysicsRecordMarker );
	recorder.Write( kObjectRecordVersion );
	recorder.Write( reinterpret_cast< uintp >( pBody->GetShape() ) );
	pBody->GetBodyCreationSettings().SaveBinaryState( recorder );
	pJoltObject->SaveObjectState( recorder );
	return static_cast<unsigned int>( recorder.saveSize );
}

void JoltPhysicsEnvironment::SerializeObjectToBuffer( IPhysicsObject *pObject, unsigned char *pBuffer, unsigned int bufferSize )
{
	JoltPhysicsObject *pJoltObject = static_cast<JoltPhysicsObject *>( pObject );
	const JPH::Body *pBody = pJoltObject->GetBody();

	VJoltStateRecorder recorder( pBuffer, bufferSize );

	// Write shape
	recorder.Write( kPhysicsRecordMarker );
	recorder.Write( kObjectRecordVersion );
	recorder.Write( const_cast<void *>( reinterpret_cast<const void *>( pBody->GetShape() ) ) );

	// Write body creation settings
	JPH::BodyCreationSettings bodyCreationSettings = pBody->GetBodyCreationSettings();
	bodyCreationSettings.SaveBinaryState( recorder );

	pJoltObject->SaveObjectState( recorder );
}

IPhysicsObject *JoltPhysicsEnvironment::UnserializeObjectFromBuffer( void *pGameData, unsigned char *pBuffer, unsigned int bufferSize, bool enableCollisions )
{
    if ( !pBuffer || !bufferSize ) return nullptr;
	VJoltStateRecorder recorder( pBuffer, bufferSize, CUtlBuffer::READ_ONLY );

	// Read shape
	uintp shapePointer;
	uint32 stateVersion;
	if ( !ReadPhysicsRecordHeader( recorder, shapePointer, stateVersion, kObjectRecordVersion ) )
		return nullptr;
	JPH::Shape *pShape = reinterpret_cast< JPH::Shape * >( shapePointer );

	// Read body creation settings
	JPH::BodyCreationSettings bodyCreationSettings;
	bodyCreationSettings.RestoreBinaryState( recorder );
    if ( recorder.IsFailed() ) return nullptr;

	bodyCreationSettings.SetShape( pShape );

	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	JPH::Body *pBody = bodyInterface.CreateBody( bodyCreationSettings );
	bodyInterface.AddBody( pBody->GetID(), JPH::EActivation::Activate );

	JoltPhysicsObject *pJoltObject = new JoltPhysicsObject( pBody, this, pGameData, recorder, stateVersion );
    if ( recorder.IsFailed() )
    {
        DestroyObject( pJoltObject );
        return nullptr;
    }
	pJoltObject->EnableCollisions( enableCollisions );
	return pJoltObject;
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::EnableConstraintNotify( bool bEnable )
{
	m_EnableConstraintNotify = bEnable;
}

void JoltPhysicsEnvironment::DebugCheckContacts()
{
	Log_Stub( LOG_VJolt );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetAlternateGravity( const Vector &gravityVector )
{
	m_vecAlternateGravity = gravityVector;
	m_bHasAlternateGravity = true;
}

void JoltPhysicsEnvironment::GetAlternateGravity( Vector *pGravityVector ) const
{
	if ( !pGravityVector )
		return;
	if ( m_bHasAlternateGravity )
		*pGravityVector = m_vecAlternateGravity;
	else
		GetGravity( pGravityVector );
}

//-------------------------------------------------------------------------------------------------

float JoltPhysicsEnvironment::GetDeltaFrameTime( int maxTicks ) const
{
	Log_Stub( LOG_VJolt );
	// TODO(Josh): wtf to do here?
	return m_flStepTime * maxTicks;
}

void JoltPhysicsEnvironment::ForceObjectsToSleep( IPhysicsObject **pList, int listCount )
{
	for ( int i = 0; i < listCount; i++ )
		pList[ i ]->Sleep();
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::SetPredicted( bool bPredicted )
{
	Log_Stub( LOG_VJolt );
}

bool JoltPhysicsEnvironment::IsPredicted()
{
	Log_Stub( LOG_VJolt );
	return false;
}

void JoltPhysicsEnvironment::SetPredictionCommandNum( int iCommandNum )
{
	Log_Stub( LOG_VJolt );
}

int JoltPhysicsEnvironment::GetPredictionCommandNum()
{
	Log_Stub( LOG_VJolt );
	return 0;
}

void JoltPhysicsEnvironment::DoneReferencingPreviousCommands( int iCommandNum )
{
	Log_Stub( LOG_VJolt );
}

void JoltPhysicsEnvironment::RestorePredictedSimulation()
{
	Log_Stub( LOG_VJolt );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::DestroyCollideOnDeadObjectFlush( CPhysCollide *pCollide )
{
	// If this collide is part of a dead object, add it to a queue to delete.
	for ( JoltPhysicsObject *pObject : m_pDeadObjects )
	{
		if ( pObject->GetCollide() == pCollide )
		{
			if ( !VectorContains( m_pDeadObjectCollides, pCollide ) )
				m_pDeadObjectCollides.push_back( pCollide );
			return;
		}
	}

	// Otherwise, just delete it now.
	JoltPhysicsCollision::GetInstance().DestroyCollide( pCollide );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::ObjectTransferHandOver( JoltPhysicsObject *pObject )
{
	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	bodyInterface.AddBody( pObject->GetBodyID(), JPH::EActivation::Activate );
}

void JoltPhysicsEnvironment::NotifyConstraintDisabled( JoltPhysicsConstraint* pConstraint )
{
	if ( m_pConstraintListener && m_EnableConstraintNotify )
		m_pConstraintListener->ConstraintBroken( pConstraint );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::AddDirtyStaticBody( const JPH::BodyID &id )
{
	m_DirtyStaticBodies.push_back( id );
}

void JoltPhysicsEnvironment::RemoveDirtyStaticBody( const JPH::BodyID &id )
{
	Erase( m_DirtyStaticBodies, id );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::RemoveBodyAndDeleteObject( JoltPhysicsObject *pObject )
{
	JPH::BodyInterface &bodyInterface = m_PhysicsSystem.GetBodyInterfaceNoLock();
	// Anything resting on the object must fall once it is gone.
	pObject->WakeTouchingBodies();
	bodyInterface.RemoveBody( pObject->GetBodyID() );
	m_ContactListener.RemoveContactsForObject( pObject );
	m_ActivationListener.Purge( pObject );
	delete pObject;
}

void JoltPhysicsEnvironment::DeleteDeadObjects()
{
	for ( JoltPhysicsObject *pObject : m_pDeadObjects )
		RemoveBodyAndDeleteObject( pObject );
	m_pDeadObjects.clear();

	for ( JoltPhysicsConstraint *pConstraint : m_pDeadConstraints )
		delete pConstraint;
	m_pDeadConstraints.clear();

	for ( CPhysCollide *pCollide : m_pDeadObjectCollides )
		JoltPhysicsCollision::GetInstance().DestroyCollide( pCollide );
	m_pDeadObjectCollides.clear();
}

//-------------------------------------------------------------------------------------------------

template < typename T >
void JoltPhysicsEnvironment::AddPhysicsSaveRestorePointer( uintp oldPtr, T* newPtr )
{
	VJoltAssert( oldPtr != 0 );
	VJoltAssert( newPtr != 0 );

	m_SaveRestorePointerMap[ oldPtr ] = reinterpret_cast< void * >( newPtr );
}

template < typename T >
T *JoltPhysicsEnvironment::LookupPhysicsSaveRestorePointer( uintp oldPtr )
{
	if ( !oldPtr )
		return nullptr;

	auto iter = m_SaveRestorePointerMap.find( oldPtr );
	if ( iter == m_SaveRestorePointerMap.end() )
		return nullptr;

	return reinterpret_cast< T * >( iter->second );
}

//-------------------------------------------------------------------------------------------------

void JoltPhysicsEnvironment::HandleDebugDumpingEnvironment( void *pReturnAddress )
{
	if ( !s_bShouldDumpEnvironmentClient && !s_bShouldDumpEnvironmentServer )
		return;

	// Josh:
	// Check if we were called by either server.dll or client.dll
	// so we get the right environment.
	// (Client will only have ragdolls etc)
	char szModulePath[MAX_PATH];
	GetCallingFunctionModulePath( pReturnAddress, szModulePath, MAX_PATH );
	const char* pszModuleFileName = V_UnqualifiedFileName( szModulePath );

	bool bIsServerDumping = StringHasPrefix( pszModuleFileName, "server" ) && s_bShouldDumpEnvironmentServer;
	bool bIsClientDumping = StringHasPrefix( pszModuleFileName, "client" ) && s_bShouldDumpEnvironmentClient;

	VJoltAssertMsg( !StringHasPrefix( pszModuleFileName, "vphysics" ), "Should never get vphysics as the calling module, this only looks up 1 call in the stack." );

	if ( !bIsServerDumping && !bIsClientDumping )
		return;

	JoltStateRecorderFile recorder( s_szNextEnvironmentDumpPath, false );
	if ( recorder.IsValid() )
	{
		JPH::PhysicsScene scene;
		scene.FromPhysicsSystem( &m_PhysicsSystem );
		scene.SaveBinaryState( recorder, true, true );
	}
	else
		Log_Warning( LOG_VJolt, "Failed to open stream to dump environment to file %s!\n", s_szNextEnvironmentDumpPath );

	s_bShouldDumpEnvironmentClient = false;
	s_bShouldDumpEnvironmentServer = false;
}
