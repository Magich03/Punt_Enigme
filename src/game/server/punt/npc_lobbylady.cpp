#include "cbase.h"
#include "ai_baseactor.h"
#include "ai_hull.h"
#include "choreoevent.h"
#include "tier0/memdbgon.h"

extern ConVar sv_speed_normal;

class CNPC_LobbyLady : public CAI_BaseActor
{
public:
 DECLARE_CLASS( CNPC_LobbyLady, CAI_BaseActor );
 DECLARE_DATADESC();

 void SetReceptionPose( const char *name )
 {
  int sequence = LookupSequence( name );
  if ( sequence < 0 )
   return;

  if ( IsValidLayer( m_iReceptionLayer ) )
  {
   if ( GetLayerSequence( m_iReceptionLayer ) == sequence )
    return;
   FastRemoveLayer( m_iReceptionLayer );
  }

  m_iReceptionLayer = AddLayeredSequence( sequence, 0 );
  if ( IsValidLayer( m_iReceptionLayer ) )
   SetLayerAutokill( m_iReceptionLayer, false );
 }

 bool StartSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event,
                       CChoreoActor *actor, CBaseEntity *target ) override
 {
  if ( m_bReception && event && ( event->GetType() == CChoreoEvent::GESTURE || event->GetType() == CChoreoEvent::SEQUENCE ) )
  {
   const char *name = event->GetParameters();
   static const char prefix[] = "lobbylady_scripted_intro_";
   if ( !V_strnicmp( name, prefix, sizeof( prefix ) - 1 ) )
   {
    SetReceptionPose( name );
    m_bOfferingGun = !V_stricmp( name, "lobbylady_scripted_intro_getPuntGun" );
    if ( m_bOfferingGun )
     m_OnOfferGun.FireOutput( this, this );
    return false;
   }
   if ( !V_strnicmp( name, "ges_", 4 ) )
    return false;
  }
  return BaseClass::StartSceneEvent( info, scene, event, actor, target );
 }


 void Activate() override
 {
  BaseClass::Activate();
  if ( !m_bReception ) return;
  if ( m_iszBook != NULL_STRING )
   m_hBook = gEntList.FindEntityByName( NULL, m_iszBook );
  if ( m_iszGun != NULL_STRING )
   m_hGun = gEntList.FindEntityByName( NULL, m_iszGun );
  if ( m_hBook )
   m_hBook->SetMoveType( MOVETYPE_NONE );
  if ( !m_bEscorting && (m_hBook || m_hGun) )
   SetContextThink( &CNPC_LobbyLady::UpdateHandoff, gpGlobals->curtime, "Reception" );
 }

 void UpdateHandoff()
 {
  if ( m_bEscorting ) return;
  SetContextThink( &CNPC_LobbyLady::UpdateHandoff, gpGlobals->curtime, "Reception" );
  if ( !IsValidLayer( m_iReceptionLayer ) ) return;
  float cycle = GetLayerCycle( m_iReceptionLayer );
  const char *pose = GetSequenceName( GetLayerSequence( m_iReceptionLayer ) );
  if ( m_hBook )
  {
   float hold = 0.0f;
   if ( !V_stricmp( pose, "lobbylady_scripted_intro_sit_to_binder" ) )
    hold = SimpleSpline( RemapValClamped( cycle, 0.80f, 0.98f, 0.0f, 1.0f ) );
   else if ( !V_stricmp( pose, "lobbylady_scripted_intro_sit_binder_loop" ) )
    hold = 1.0f;
   else if ( m_bOfferingGun )
    hold = SimpleSpline( RemapValClamped( cycle, 0.0f, 0.08f, 1.0f, 0.0f ) );

   Vector offset = Lerp( hold, Vector( 6.5f, -4.3f, 0.14f ), Vector( -4.7f, 10.4f, 1.45f ) );
   offset.z += 11.0f * hold * (1.0f - hold);
   m_hBook->SetAbsOrigin( GetAbsOrigin() + offset );
  }

  if ( !m_bOfferingGun || !m_hGun || cycle < 0.19f ) return;
  Vector right, left;
  if ( !GetAttachment( LookupAttachment( "anim_attachment_RH" ), right ) ||
       !GetAttachment( LookupAttachment( "anim_attachment_LH" ), left ) ) return;

  Vector grip = ( right + left ) * 0.5f;
  Vector span = left - right;
  float place = SimpleSpline( RemapValClamped( cycle, 0.72f, 0.84f, 0.0f, 1.0f ) );
  float reach = SimpleSpline( RemapValClamped( cycle, 0.50f, 0.69f, 0.0f, 1.0f ) );
  grip.z = MAX( grip.z + 2.0f - 3.5f * reach, GetAbsOrigin().z + 5.4f );
  grip.y -= 1.0f + 6.0f * reach;
  const Vector table = GetAbsOrigin() + Vector( 3, -37, 37.4f );
  m_hGun->SetAbsOrigin( Lerp( place, grip, table ) );
  float yaw = clamp( RAD2DEG( atan2f( span.y, MAX( 8.0f, span.x ) ) ), -32.0f, 32.0f );
  float tilt = clamp( RAD2DEG( atan2f( span.z, 15.0f ) ), -18.0f, 18.0f );
  m_hGun->SetAbsAngles( QAngle( 0, 90 + yaw * (1-place) * (1-0.7f * reach), -tilt * (1-place) ) );
 }

 void EscortThink()
 {
  const float dt = clamp( gpGlobals->curtime - m_flLastStepTime, 0.0f, 0.1f );
  m_flLastStepTime = gpGlobals->curtime;
  Vector origin = GetAbsOrigin();
  Vector delta = m_vecGoal - origin;
  float distance = delta.Length();
  bool walking = distance > 0.25f && !m_bWaiting;
  CBasePlayer *player = UTIL_GetLocalPlayer();
  if ( m_bWaiting && player ) delta = player->GetAbsOrigin() - origin;
  float yaw = (walking || m_bWaiting) ? UTIL_VecToYaw( delta ) : GetAbsAngles().y;
  float facing = ApproachAngle( yaw, GetAbsAngles().y, dt * 205.0f );
  SetAbsAngles( QAngle( 0, facing, 0 ) );
  const bool aligned = fabsf( AngleDiff( yaw, facing ) ) < 42.0f;
  const float pace = MAX( 0.0f, sv_speed_normal.GetFloat() ) * 1.05f;
  m_flSpeed = Approach( walking && aligned ? pace : 0.0f, m_flSpeed, dt * 500.0f );
  if ( walking && aligned )
   SetAbsOrigin( origin + delta * MIN( 1.0f, dt * m_flSpeed / MAX( 0.25f, delta.Length2D() ) ) );
  if ( IsValidLayer( m_iWalkLayer ) )
  {
   const float travel = ( GetAbsOrigin() - origin ).Length2D();
   const float stride = m_flStrideSpeed * SequenceDuration( GetLayerSequence( m_iWalkLayer ) );
   float cycle = GetLayerCycle( m_iWalkLayer );
   if ( !IsFinite( cycle ) || cycle < 0.0f || cycle >= 1.0f )
    cycle = 0.0f;
   const float advance = stride > 0.0f && IsFinite( travel ) ? travel / stride : 0.0f;
   SetLayerPlaybackRate( m_iWalkLayer, 0.0f );
   SetLayerCycle( m_iWalkLayer, fmodf( cycle + advance, 1.0f ), cycle );
   SetLayerWeight( m_iWalkLayer, MIN( 1.0f, m_flSpeed / m_flStrideSpeed ) );
  }
  SetContextThink( &CNPC_LobbyLady::EscortThink, gpGlobals->curtime, "Escort" );
 }

 void InputWalkTo( inputdata_t &data )
 {
  if ( !m_bReception ) return;
  data.value.Vector3D( m_vecGoal );
  Vector path = m_vecGoal - GetAbsOrigin();
  float slope = path.z / MAX( 1.0f, path.Length2D() );
  const char *stride = slope > 0.15f ? "molly_escort_up" : slope < -0.15f ? "molly_escort_down" : "molly_escort_walk";
  m_flStrideSpeed = slope > 0.15f ? 72.5f : slope < -0.15f ? 77.5f : 86.4f;
  if ( m_bEscorting )
  {
   SetStride( stride );
   return;
  }
  m_bEscorting = true;
  m_flLastStepTime = gpGlobals->curtime;
  AddSolidFlags( FSOLID_NOT_SOLID );
  SetMoveType( MOVETYPE_NONE );
  SetAbsVelocity( vec3_origin );
  SetReceptionPose( "molly_escort_idle" );
  SetStride( stride );
  EscortThink();
 }

 void SetStride( const char *stride )
 {
  int walk = LookupSequence( stride );
  if ( walk < 0 ) return;
  float cycle = 0;
  if ( IsValidLayer( m_iWalkLayer ) )
  {
   if ( GetLayerSequence( m_iWalkLayer ) == walk ) return;
   cycle = GetLayerCycle( m_iWalkLayer );
   FastRemoveLayer( m_iWalkLayer );
  }
  m_iWalkLayer = AddLayeredSequence( walk, 1 );
  if ( IsValidLayer( m_iWalkLayer ) )
  {
   if ( !IsFinite( cycle ) || cycle < 0.0f || cycle >= 1.0f )
    cycle = 0.0f;
   SetLayerCycle( m_iWalkLayer, cycle, cycle );
   SetLayerPlaybackRate( m_iWalkLayer, 0.0f );
   SetLayerWeight( m_iWalkLayer, MIN( m_flSpeed / m_flStrideSpeed, 1.0f ) );
   SetLayerAutokill( m_iWalkLayer, false );
  }
 }

 void InputWait( inputdata_t &data )
 {
  m_bWaiting = data.value.Bool();
 }

 void PrescheduleThink() override
 {
  BaseClass::PrescheduleThink();

  if ( m_bOfferingGun && IsValidLayer( m_iReceptionLayer ) && GetLayerCycle( m_iReceptionLayer ) >= 1.0f )
  {
   m_bOfferingGun = false;
   SetReceptionPose( "molly_escort_idle" );
   m_OnGunReady.FireOutput( this, this );
  }
 }

 void Precache() override
 {
  PrecacheModel( "models/characters/lobbylady/lobbylady.mdl" );
  BaseClass::Precache();
 }
 void Spawn() override
 {
  Precache();
  BaseClass::Spawn();
  SetBlocksLOS( false );
  SetModel( "models/characters/lobbylady/lobbylady.mdl" );
  SetHullType( HULL_HUMAN );
  SetHullSizeNormal();
  SetSolid( SOLID_BBOX );
  AddSolidFlags( FSOLID_NOT_STANDABLE );
  SetMoveType( MOVETYPE_STEP );
  SetBloodColor( DONT_BLEED );
  m_iHealth = 8;
  m_flFieldOfView = 0.5f;
  m_NPCState = NPC_STATE_NONE;
  SetImpactEnergyScale( 0.0f );
  CapabilitiesAdd( bits_CAP_MOVE_GROUND | bits_CAP_TURN_HEAD | bits_CAP_ANIMATEDFACE | bits_CAP_FRIENDLY_DMG_IMMUNE );
  NPCInit();
  m_iReceptionLayer = m_iWalkLayer = -1;
  m_bOfferingGun = m_bEscorting = m_bWaiting = false;
  m_flSpeed = 0.0f;
  if ( m_bReception )
  {
   m_takedamage = DAMAGE_NO;
   SetReceptionPose( "lobbylady_scripted_intro_type_loop" );
  }
 }
 Class_T Classify() override { return CLASS_PLAYER_ALLY_VITAL; }
 Disposition_t IRelationType( CBaseEntity *pTarget ) override { return D_NU; }
 int GetSoundInterests() override { return 0; }
 int SelectSchedule() override
 {
  BehaviorSelectSchedule();
  return BaseClass::SelectSchedule();
 }

private:
 string_t m_iszBook, m_iszGun;
 EHANDLE m_hBook, m_hGun;
 Vector m_vecGoal;
 int m_iWalkLayer;
 float m_flStrideSpeed;
 float m_flSpeed;
 float m_flLastStepTime;
 bool m_bWaiting;
 bool m_bEscorting;
 bool m_bReception;
 int m_iReceptionLayer;
 bool m_bOfferingGun;
 COutputEvent m_OnOfferGun;
 COutputEvent m_OnGunReady;
};

BEGIN_DATADESC( CNPC_LobbyLady )
 DEFINE_KEYFIELD( m_bReception, FIELD_BOOLEAN, "Reception" ),
 DEFINE_KEYFIELD( m_iszBook, FIELD_STRING, "ReceptionBook" ),
 DEFINE_KEYFIELD( m_iszGun, FIELD_STRING, "DisplayGun" ),
 DEFINE_FIELD( m_hBook, FIELD_EHANDLE ),
 DEFINE_FIELD( m_hGun, FIELD_EHANDLE ),
 DEFINE_FIELD( m_vecGoal, FIELD_POSITION_VECTOR ),
 DEFINE_FIELD( m_iWalkLayer, FIELD_INTEGER ),
 DEFINE_FIELD( m_flStrideSpeed, FIELD_FLOAT ),
 DEFINE_FIELD( m_flSpeed, FIELD_FLOAT ),
 DEFINE_FIELD( m_flLastStepTime, FIELD_TIME ),
 DEFINE_FIELD( m_bWaiting, FIELD_BOOLEAN ),
 DEFINE_FIELD( m_bEscorting, FIELD_BOOLEAN ),
 DEFINE_THINKFUNC( EscortThink ),
 DEFINE_THINKFUNC( UpdateHandoff ),
 DEFINE_INPUTFUNC( FIELD_VECTOR, "WalkTo", InputWalkTo ),
 DEFINE_INPUTFUNC( FIELD_BOOLEAN, "WaitForPlayer", InputWait ),
 DEFINE_FIELD( m_iReceptionLayer, FIELD_INTEGER ),
 DEFINE_FIELD( m_bOfferingGun, FIELD_BOOLEAN ),
 DEFINE_OUTPUT( m_OnOfferGun, "OnOfferGun" ),
 DEFINE_OUTPUT( m_OnGunReady, "OnGunReady" ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( npc_lobbylady, CNPC_LobbyLady );
