//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Client-side physics prediction support interfaces and trackers
//
//=============================================================================//

#ifndef PHYSICS_PREDICTION_H
#define PHYSICS_PREDICTION_H
#ifdef _WIN32
#pragma once
#endif

#include "ivp_physics.hxx"
#include "ivp_controller.hxx"
#include "utlvector.h"

class CPredictableControllerSimulationOrderTracker;

abstract_class IPredictable_Controller_Independant : public IVP_Controller_Independent
{
public:
	virtual bool IsPredicted( void ) = 0;
	virtual void SetCallOrderRegistrar( CPredictableControllerSimulationOrderTracker *pRegistrar ) = 0;
	virtual void Prediction_Resimulate( float fSimulationTime ) = 0;
};

class CPredictable_Controller_Independant_Stub : public IPredictable_Controller_Independant
{
public:
	virtual bool IsPredicted( void ) { return true; }
	virtual void SetCallOrderRegistrar( CPredictableControllerSimulationOrderTracker *pRegistrar ) {}
	virtual void Prediction_Resimulate( float fSimulationTime ) {}

	virtual IVP_U_Vector<IVP_Core> *get_associated_controlled_cores() { return NULL; }
	virtual void do_simulation_controller( IVP_Event_Sim *, IVP_U_Vector<IVP_Core> * ) {}
	virtual IVP_CONTROLLER_PRIORITY get_controller_priority() { return IVP_CP_NONE; }
};

class CPredictableControllerSimulationOrderTracker
{
public:
	void RegisterSimulation( IPredictable_Controller_Independant *pController );
	void IsDeleting( IPredictable_Controller_Independant *pController );

protected:
	CUtlVector<IPredictable_Controller_Independant *> m_CallOrder;
};

class CPredictableControllerSimulationOrderTracker_Manager : public CPredictableControllerSimulationOrderTracker
{
public:
	void MarkCommandStart( int iCommandNum );
	void MarkCommandEnd( void );
	void DoneReferencingPreviousCommands( int iCommandNum );
	void ResimulateCommand( int iCommandNum, float fSimulationTime );

private:
	struct CallOrderEntry_t
	{
		int iCommandNum;
		int iControllerCallOrderStart;
		int iControllerCallOrderCount;
	};
	CUtlVector<CallOrderEntry_t> m_Commands;
};

#endif // PHYSICS_PREDICTION_H
