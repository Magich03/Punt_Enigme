//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef PHYSICS_MOTIONCONTROLLER_H
#define PHYSICS_MOTIONCONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

#include "ivp_controller.hxx"
#include "physics_prediction.h"
#include "utlvector.h"

class IPhysicsMotionController;
class CPhysicsEnvironment;
class IMotionEvent;
class CPredictedPhysicsObject;
struct vphysics_save_motioncontroller_t;

class CPhysicsMotionController : public IPredictable_Controller_Independant, public IPhysicsMotionController
{
public:
	CPhysicsMotionController( IMotionEvent *pHandler, CPhysicsEnvironment *pVEnv );
	virtual ~CPhysicsMotionController( void );
	virtual void do_simulation_controller( IVP_Event_Sim *event, IVP_U_Vector<IVP_Core> *core_list );
	virtual IVP_CONTROLLER_PRIORITY get_controller_priority();
	virtual void core_is_going_to_be_deleted_event( IVP_Core *core )
	{
		m_coreList.FindAndRemove( core );
	}
	virtual const char *get_controller_name() { return "vphysics:motion"; }

	virtual void SetEventHandler( IMotionEvent *handler );
	virtual void AttachObject( IPhysicsObject *pObject, bool checkIfAlreadyAttached );
	virtual void DetachObject( IPhysicsObject *pObject );

	void RemoveCore( IVP_Core *pCore );

	// Save/load
	void WriteToTemplate( vphysics_save_motioncontroller_t &controllerTemplate );
	void InitFromTemplate( const vphysics_save_motioncontroller_t &controllerTemplate );

	// returns the number of objects currently attached to the controller
	virtual int CountObjects( void )
	{
		return m_coreList.Count();
	}
	// NOTE: pObjectList is an array with at least CountObjects() allocated
	virtual void GetObjects( IPhysicsObject **pObjectList )
	{
		for ( int i = 0; i < m_coreList.Count(); i++ )
		{
			IVP_Core *pCore = m_coreList[i];

			IVP_Real_Object *pivp = pCore->objects.element_at( 0 );
			IPhysicsObject *pPhys = static_cast<IPhysicsObject *>( pivp->client_data );
			// copy out
			pObjectList[i] = pPhys;
		}
	}

	// detaches all attached objects
	virtual void ClearObjects( void )
	{
		while ( m_coreList.Count() )
		{
			int x = m_coreList.Count() - 1;
			IVP_Core *pCore = m_coreList[x];
			RemoveCore( pCore );
		}
	}

	// wakes up all attached objects
	virtual void WakeObjects( void )
	{
		for ( int i = 0; i < m_coreList.Count(); i++ )
		{
			IVP_Core *pCore = m_coreList[i];
			pCore->ensure_core_to_be_in_simulation();
		}
	}
	virtual void SetPriority( priority_t priority );

	// IPredictable_Controller_Independant
	virtual bool IsPredicted( void ) { return false; }
	virtual void SetCallOrderRegistrar( CPredictableControllerSimulationOrderTracker *pRegistrar ) {}
	virtual void Prediction_Resimulate( float fSimulationTime ) {}

protected:
	IMotionEvent			*m_handler;
	CUtlVector<IVP_Core *>	m_coreList;
	CPhysicsEnvironment		*m_pVEnv;
	int						m_priority;
};

class CPredictedPhysicsMotionController : public CPhysicsMotionController
{
	typedef CPhysicsMotionController BaseClass;
public:
	CPredictedPhysicsMotionController( IMotionEvent *pHandler, CPhysicsEnvironment *pVEnv );
	virtual ~CPredictedPhysicsMotionController( void );

	virtual bool IsPredicted( void ) { return true; }
	virtual void do_simulation_controller( IVP_Event_Sim *event, IVP_U_Vector<IVP_Core> *core_list );
	void OnPredictionCommandChanged( int iCommandNum, bool bBackup );
	virtual void Prediction_Resimulate( float fSimulationTime );
	void DoneReferencingPreviousCommands( int iCommandNum );
	virtual void SetCallOrderRegistrar( CPredictableControllerSimulationOrderTracker *pRegistrar ) { m_pCallOrderRegistrar = pRegistrar; }

protected:
	struct PredictionCommandOffsets_t
	{
		int iCommandNum;
		int iStartOffset;
		int iEntryCount;
	};

	CUtlVector<CPredictedPhysicsObject *> m_PredictionObjectBackupSets;
	CUtlVector<PredictionCommandOffsets_t> m_PredictionBackups;
	PredictionCommandOffsets_t *m_pReferencedBackup;
	CPredictableControllerSimulationOrderTracker *m_pCallOrderRegistrar;
};

IPhysicsMotionController *CreateMotionController( CPhysicsEnvironment *pEnv, IMotionEvent *pHandler, bool bPredicted );

#endif // PHYSICS_MOTIONCONTROLLER_H
