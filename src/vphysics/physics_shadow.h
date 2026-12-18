//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef PHYSICS_SHADOW_H
#define PHYSICS_SHADOW_H
#pragma once

#include "ivp_physics.hxx"
#include "ivp_listener_object.hxx"
#include "vphysics/player_controller.h"
#include "physics_prediction.h"
#include "physics_object.h"

class CPhysicsObject;
class CPredictedPhysicsObject;
class IPhysicsShadowController;
class IPhysicsPlayerController;
class CShadowController;
struct vphysics_save_cshadowcontroller_t;

extern CShadowController *CreateShadowController( CPhysicsObject *pObject, bool allowTranslation, bool allowRotation );
extern IPhysicsPlayerController *CreatePlayerController( CPhysicsObject *pObject, bool bPredicted );
extern void DestroyPlayerController( IPhysicsPlayerController *pController );

extern void ComputeController( IVP_U_Float_Point &currentSpeed, const IVP_U_Float_Point &delta, const IVP_U_Float_Point &maxSpeed, float scaleDelta, float damping );

struct shadowcontrol_params_t
{
	shadowcontrol_params_t() 
	{ 
		lastPosition.set_to_zero(); 
		lastImpulse.set_to_zero();
	}

	IVP_U_Point			targetPosition;
	IVP_U_Quat			targetRotation;
	IVP_U_Point			lastPosition;		// estimate for where the object should be, used to compute error for teleport
	IVP_U_Float_Point	lastImpulse;		// Impulse applied last frame
	float				maxAngular;
	float				maxDampAngular;
	float				maxSpeed;
	float				maxDampSpeed;
	float				dampFactor;
	float				teleportDistance;
};

float ComputeShadowControllerHL( CPhysicsObject *pObject, const hlshadowcontrol_params_t &params, float secondsToArrival, float dt );
float ComputeShadowControllerIVP( IVP_Real_Object *pivp, shadowcontrol_params_t &params, float secondsToArrival, float dt );

const int MAX_LIST_NORMALS = 8;
class CNormalList
{
public:
	CNormalList() {}
	CNormalList( const CNormalList &other ) { m_Normals = other.m_Normals; }

	bool IsFull() { return m_Normals.Count() == MAX_LIST_NORMALS; }
	void AddNormal( const Vector &normal )
	{
		if ( IsFull() )
			return;

		for ( int i = m_Normals.Count(); --i >= 0; )
		{
			if ( DotProduct( m_Normals[i], normal ) > 0.99f )
				return;
		}
		m_Normals.AddToTail( normal );
	}

	bool HasPositiveProjection( const Vector &vec )
	{
		for ( int i = m_Normals.Count(); --i >= 0; )
		{
			if ( DotProduct( m_Normals[i], vec ) > 0 )
				return true;
		}
		return false;
	}

	Vector ClampVector( const Vector &inVector, float limitVel )
	{
		if ( m_Normals.Count() > 2 )
		{
			for ( int i = 0; i < m_Normals.Count(); i++ )
			{
				if ( DotProduct( inVector, m_Normals[i] ) > 0 )
				{
					return vec3_origin;
				}
			}
		}
		else
		{
			if ( m_Normals.Count() == 2 )
			{
				Vector crease;
				CrossProduct( m_Normals[0], m_Normals[1], crease );
				float dot = DotProduct( inVector, crease );
				return crease * dot;
			}
			else if ( m_Normals.Count() == 1 )
			{
				float dot = DotProduct( inVector, m_Normals[0] );
				if ( dot > limitVel )
				{
					return inVector + m_Normals[0] * ( limitVel - dot );
				}
			}
		}
		return inVector;
	}

	void RemoveAll() { m_Normals.RemoveAll(); }
	int Count() const { return m_Normals.Count(); }

private:
	CUtlVectorFixed<Vector, MAX_LIST_NORMALS> m_Normals;
};

class CShadowController : public IVP_Controller_Independent, public IPhysicsShadowController
{
public:
	CShadowController();
	CShadowController( CPhysicsObject *pObject, bool allowTranslation, bool allowRotation );
	~CShadowController( void );

	// ipion interfaces
	void do_simulation_controller( IVP_Event_Sim *es, IVP_U_Vector<IVP_Core> *cores );
	virtual IVP_CONTROLLER_PRIORITY get_controller_priority() { return IVP_CP_MOTION; }
	virtual const char *get_controller_name() { return "vphysics:shadow"; }

	void SetObject( IPhysicsObject *pObject );
	void Update( const Vector &position, const QAngle &angles, float secondsToArrival );
	void MaxSpeed( float maxSpeed, float maxAngularSpeed );
	virtual void StepUp( float height );
	virtual void SetTeleportDistance( float teleportDistance );
	virtual bool AllowsTranslation() { return m_allowsTranslation; }
	virtual bool AllowsRotation() { return m_allowsRotation; }

	virtual void GetLastImpulse( Vector *pOut )
	{
		ConvertPositionToHL( m_shadow.lastImpulse, *pOut );
	}
	bool IsEnabled() { return m_enabled; }
	void Enable( bool bEnable )
	{
		m_enabled = bEnable;
	}

	void WriteToTemplate( vphysics_save_cshadowcontroller_t &controllerTemplate );
	void InitFromTemplate( const vphysics_save_cshadowcontroller_t &controllerTemplate );

	virtual void SetPhysicallyControlled( bool isPhysicallyControlled ) { m_isPhysicallyControlled = isPhysicallyControlled; }
	virtual bool IsPhysicallyControlled() { return m_isPhysicallyControlled; }

	virtual void UseShadowMaterial( bool bUseShadowMaterial )
	{
		if ( !m_pObject )
			return;

		int current = m_pObject->GetMaterialIndexInternal();
		int target = bUseShadowMaterial ? MATERIAL_INDEX_SHADOW : m_savedMaterialIndex;
		if ( target != current )
		{
			m_pObject->SetMaterialIndex( target );
		}
	}

	virtual void ObjectMaterialChanged( int materialIndex )
	{
		if ( !m_pObject )
			return;
		m_savedMaterialIndex = materialIndex;
	}

	virtual float GetTargetPosition( Vector *pPositionOut, QAngle *pAnglesOut );

	virtual float GetTeleportDistance( void );
	virtual void GetMaxSpeed( float *pMaxSpeedOut, float *pMaxAngularSpeedOut );

	void Update_Internal( const Vector &position, const QAngle &angles, float secondsToArrival );

private:
	void AttachObject( void );
	void DetachObject( void );

	CPhysicsObject			*m_pObject;
	float					m_secondsToArrival;
	unsigned short			m_savedMaterialIndex;
	bool					m_enabled : 1;
	bool					m_allowsTranslation : 1;
	bool					m_allowsRotation : 1;
	bool					m_isPhysicallyControlled : 1;
	shadowcontrol_params_t	m_shadow;
	float					m_savedMass;
	unsigned int			m_savedFlags;
	IVP_U_Float_Point		m_saveRot;
	IVP_U_Float_Point		m_savedRI;
};

class CPlayerController : public IPredictable_Controller_Independant, public IPhysicsPlayerController, public IVP_Listener_Object
{
public:
	CPlayerController( CPhysicsObject *pObject );
	~CPlayerController( void );

	// ipion interfaces
	void do_simulation_controller( IVP_Event_Sim *es, IVP_U_Vector<IVP_Core> *cores );
	virtual IVP_CONTROLLER_PRIORITY get_controller_priority() { return (IVP_CONTROLLER_PRIORITY)(IVP_CP_MOTION + 1); }
	virtual const char *get_controller_name() { return "vphysics:player"; }

	void SetObject( IPhysicsObject *pObject );
	void SetEventHandler( IPhysicsPlayerControllerEvent *handler );
	void Update( const Vector& position, const Vector& velocity, float secondsToArrival, bool onground, IPhysicsObject *ground );
	void MaxSpeed( const Vector &velocity );
	bool IsInContact( void );
	virtual bool WasFrozen()
	{
		IVP_Real_Object *pivp = m_pObject->GetObject();
		IVP_Core *pCore = pivp->get_core();
		return pCore->temporarily_unmovable ? true : false;
	}
	virtual uint32 GetContactState( uint16 nGameFlags );

	void ForceTeleportToCurrentPosition()
	{
		m_forceTeleport = true;
	}

	int GetShadowPosition( Vector *position, QAngle *angles )
	{
		IVP_U_Matrix matrix;

		IVP_Environment *pEnv = m_pObject->GetObject()->get_environment();

		double psi = pEnv->get_next_PSI_time().get_seconds();
		m_pObject->GetObject()->calc_at_matrix( psi, &matrix );
		if ( angles )
		{
			ConvertRotationToHL( matrix, *angles );
		}
		if ( position )
		{
			ConvertPositionToHL( matrix.vv, *position );
		}

		return 1;
	}
	void GetShadowVelocity( Vector *velocity );
	virtual void GetLastImpulse( Vector *pOut )
	{
		ConvertPositionToHL( m_lastImpulse, *pOut );
	}

	virtual void StepUp( float height );
	virtual void Jump();
	virtual IPhysicsObject *GetObject() { return m_pObject; }

	virtual void SetPushMassLimit( float maxPushMass )
	{
		m_pushableMassLimit = maxPushMass;
	}

	virtual void SetPushSpeedLimit( float maxPushSpeed )
	{
		m_pushableSpeedLimit = maxPushSpeed;
	}

	virtual float GetPushMassLimit() { return m_pushableMassLimit; }
	virtual float GetPushSpeedLimit() { return m_pushableSpeedLimit; }

	// Object listener
	virtual void event_object_deleted( IVP_Event_Object *pEvent )
	{
		Assert( pEvent->real_object == m_pGround->GetObject() );
		m_pGround = NULL;
	}
	virtual void event_object_created( IVP_Event_Object * ) {}
	virtual void event_object_revived( IVP_Event_Object * ) {}
	virtual void event_object_frozen( IVP_Event_Object * ) {}

	// IPredictable_Controller_Independant
	virtual bool IsPredicted( void ) { return false; }
	virtual void SetCallOrderRegistrar( CPredictableControllerSimulationOrderTracker *pRegistrar ) {}
	virtual void Prediction_Resimulate( float fSimulationTime ) {}

protected:
	void AttachObject( void );
	void DetachObject( void );
	int TryTeleportObject( void );
	void SetGround( CPhysicsObject *pGroundObject );

	CPhysicsObject		*m_pObject;
	IVP_U_Float_Point	m_saveRot;
	CPhysicsObject		*m_pGround;	// Uses object listener to clear - so ok to hold over frames

	IPhysicsPlayerControllerEvent	*m_handler;
	float				m_maxDeltaPosition;
	float				m_dampFactor;
	float				m_secondsToArrival;
	float				m_pushableMassLimit;
	float				m_pushableSpeedLimit;
	IVP_U_Point			m_targetPosition;
	IVP_U_Float_Point	m_groundPosition;
	IVP_U_Float_Point	m_maxSpeed;
	IVP_U_Float_Point	m_currentSpeed;
	IVP_U_Float_Point	m_lastImpulse;
	bool				m_enable : 1;
	bool				m_onground : 1;
	bool				m_forceTeleport : 1;
	bool				m_updatedSinceLast : 5;
};

class CPredictedPlayerController : public CPlayerController
{
	typedef CPlayerController BaseClass;
	friend class CPlayerController;
public:
	CPredictedPlayerController( CPhysicsObject *pObject );

	void OnPredictionCommandChanged( int iCommandNum, bool bBackup );
	void DoneReferencingPreviousCommands( int iCommandNum );
	virtual void do_simulation_controller( IVP_Event_Sim *es, IVP_U_Vector<IVP_Core> *cores );

	CPredictedPhysicsObject *PredictedObject( void ) { return static_cast<CPredictedPhysicsObject *>( m_pObject ); }
	bool IsInThePast( void ) { return m_pReferencedBackup != NULL; }

	virtual void Update( const Vector& position, const Vector& velocity, float secondsToArrival, bool onground, IPhysicsObject *ground );
	virtual void MaxSpeed( const Vector &maxVelocity );
	virtual void SetObject( IPhysicsObject *pObject );
	virtual int GetShadowPosition( Vector *position, QAngle *angles );
	virtual void StepUp( float height );
	virtual void Jump();
	virtual void GetShadowVelocity( Vector *velocity );
	virtual void GetLastImpulse( Vector *pOut );

	virtual bool IsPredicted( void ) { return true; }
	virtual void SetCallOrderRegistrar( CPredictableControllerSimulationOrderTracker *pRegistrar ) { m_pCallOrderRegistrar = pRegistrar; }
	virtual void Prediction_Resimulate( float fSimulationTime );

protected:
	int TryTeleportObject( void );
	void SetGround( CPhysicsObject *pGroundObject );

	struct PlayerControllerPredictionBackups_t
	{
		struct BackupData_t
		{
			Vector vTargetPosition;
			Vector vGroundPosition;
			Vector vMaxSpeed;
			Vector vLastImpulse;
			Vector vCurrentSpeed;
			Vector vSimulationGravity;
			float fSecondsToArrival;
			CPhysicsObject *pGround;
			float fFrictionSnapshotLimitVel;
			CNormalList frictionSnapshotNormals;
			bool bFrictionSnapshotGround;
			bool bUpdatedSinceLast;
			bool bForceTeleport;
			bool bEnable;
			bool bOnGround;
		};

		BackupData_t Backup_OnPredictionCommandChanged;
		int iCommandNum;
	};

	PlayerControllerPredictionBackups_t::BackupData_t *m_pReferencedBackup;
	PlayerControllerPredictionBackups_t::BackupData_t m_ActiveBackup;
	CUtlVector<PlayerControllerPredictionBackups_t> m_PredictionBackups;
	CPredictableControllerSimulationOrderTracker *m_pCallOrderRegistrar;
};

#endif // PHYSICS_SHADOW_H
