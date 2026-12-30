//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Mouse & Touch input routines
//
//===========================================================================//
#if defined( WIN32 ) && !defined( _X360 )
#define _WIN32_WINNT 0x0502
#include <windows.h>
#endif

#if defined( ANDROID )
#include <sys/system_properties.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>
#include <android/sensor.h>
#endif

#include "cbase.h"
#include "hud.h"
#include "cdll_int.h"
#include "kbutton.h"
#include "basehandle.h"
#include "usercmd.h"
#include "input.h"
#include "iviewrender.h"
#include "iclientmode.h"
#include "tier0/icommandline.h"
#include "vgui/ISurface.h"
#include "vgui_controls/Controls.h"
#include "vgui/Cursor.h"
#include "cdll_client_int.h"
#include "cdll_util.h"
#include "tier1/convar_serverbounded.h"
#include "cam_thirdperson.h"
#include "inputsystem/iinputsystem.h"
#include "touch.h"

#include "c_baseplayer.h"
#include "c_cs_player.h"
#include "in_buttons.h"
#include "engine/IEngineTrace.h"
#include "icliententitylist.h"
#include "collisionutils.h"

// up / down
#define	PITCH	0
// left / right
#define	YAW		1

extern ConVar cl_sidespeed;
extern ConVar cl_forwardspeed;
extern ConVar sensitivity;
extern ConVar lookstrafe;
extern ConVar thirdperson_platformer;
extern ConVar touch_pitch;
extern ConVar touch_yaw;
extern ConVar default_fov;

extern ConVar sv_touch_aimassist;

#ifdef PORTAL
extern bool g_bUpsideDown;
#endif

ConVar touch_enable_accel("touch_enable_accel", "0", FCVAR_ARCHIVE);
ConVar touch_accel("touch_accel", "1.f", FCVAR_ARCHIVE);
ConVar touch_reverse("touch_reverse", "0", FCVAR_ARCHIVE);
ConVar touch_sensitivity("touch_sensitivity", "3.0", FCVAR_ARCHIVE, "touch look sensitivity");
ConVar touch_dynamic_speed("touch_dynamic_speed", "0", FCVAR_ARCHIVE);

ConVar touch_aimassist("touch_aimassist", "1", FCVAR_ARCHIVE, "Enable touch aim assist");
ConVar touch_aimassist_fov("touch_aimassist_fov", "6.0", FCVAR_ARCHIVE, "Aim assist activation angle in degrees");
ConVar touch_aimassist_friction("touch_aimassist_friction", "0.55", FCVAR_ARCHIVE, "Sensitivity multiplier when near enemy (0.1 - 1.0)");
ConVar touch_aimassist_magnet("touch_aimassist_magnet", "0.18", FCVAR_ARCHIVE, "Soft pull strength towards target (0.0 - 1.0)");

static float g_flLastHardwareMouseTime = -10.0f;

#if defined( ANDROID )
static bool CheckSystemProp(const char* pszName, const char* pszSubstr)
{
	char szValue[PROP_VALUE_MAX] = { 0 };
	if (__system_property_get(pszName, szValue) > 0)
	{
		if (strstr(szValue, pszSubstr) != nullptr)
			return true;
	}
	return false;
}

static bool DetectAndroidEmulator()
{
#if defined( __i386__ ) || defined( __x86_64__ )
	return true;
#endif

	if (CheckSystemProp("ro.kernel.qemu", "1"))
		return true;

	if (CheckSystemProp("ro.hardware", "goldfish") ||
		CheckSystemProp("ro.hardware", "ranchu") ||
		CheckSystemProp("ro.hardware", "vbox") ||
		CheckSystemProp("ro.hardware", "nox"))
		return true;

	if (CheckSystemProp("ro.product.board", "goldfish") ||
		CheckSystemProp("ro.product.board", "vbox"))
		return true;

	const char* arrFiles[] = {
		"/dev/socket/qemud",
		"/dev/qemu_pipe",
		"/dev/vboxguest",
		"/dev/vboxuser",
		"/system/bin/qemu-props"
	};
	for (const char* pszPath : arrFiles)
	{
		if (access(pszPath, F_OK) == 0)
			return true;
	}

	FILE* pMaps = fopen("/proc/self/maps", "r");
	if (pMaps)
	{
		char szLine[512];
		while (fgets(szLine, sizeof(szLine), pMaps))
		{
			if (strstr(szLine, "libhoudini") || strstr(szLine, "libndk_translation"))
			{
				fclose(pMaps);
				return true;
			}
		}
		fclose(pMaps);
	}

	ASensorManager* pSensorMgr = ASensorManager_getInstance();
	if (pSensorMgr)
	{
		const ASensor* pAccel = ASensorManager_getDefaultSensor(pSensorMgr, ASENSOR_TYPE_ACCELEROMETER);
		if (!pAccel)
			return true;
	}

	return false;
}
#endif // ANDROID

static bool IsEmulatorOrDesktop()
{
#if !defined( ANDROID )
	return true;
#else
	static int s_nCachedResult = -1;
	if (s_nCachedResult == -1)
	{
		s_nCachedResult = DetectAndroidEmulator() ? 1 : 0;
	}
	return (s_nCachedResult == 1);
#endif
}

static bool IsHardwareMouseActive()
{
	if (!inputsystem)
		return false;

	for (int btn = MOUSE_FIRST; btn <= MOUSE_LAST; ++btn)
	{
		if (inputsystem->IsButtonDown((ButtonCode_t)btn))
		{
			g_flLastHardwareMouseTime = gpGlobals->curtime;
			return true;
		}
	}

	if (inputsystem->IsButtonDown(KEY_W) || inputsystem->IsButtonDown(KEY_A) ||
		inputsystem->IsButtonDown(KEY_S) || inputsystem->IsButtonDown(KEY_D) ||
		inputsystem->IsButtonDown(KEY_SPACE) || inputsystem->IsButtonDown(KEY_LCONTROL))
	{
		g_flLastHardwareMouseTime = gpGlobals->curtime;
		return true;
	}

	if ((gpGlobals->curtime - g_flLastHardwareMouseTime) < 5.0f)
		return true;

	return false;
}

static bool IsPlayerFlashed(C_BasePlayer* pLocal)
{
	C_CSPlayer* pCSPlayer = ToCSPlayer(pLocal);
	if (!pCSPlayer)
		return false;

	if (pCSPlayer->m_flFlashBangTime > gpGlobals->curtime && pCSPlayer->m_flFlashDuration > 0.0f)
	{
		float flRemaining = pCSPlayer->m_flFlashBangTime - gpGlobals->curtime;
		float flAlpha = (flRemaining / pCSPlayer->m_flFlashDuration) * 255.0f;

		if (flAlpha > 115.0f)
			return true;
	}

	return false;
}

static bool IsLineBlockedBySmoke(const Vector& vecStart, const Vector& vecEnd)
{
	const float flSmokeRadius = 144.0f;
	const float flSmokeRadiusSqr = flSmokeRadius * flSmokeRadius;

	int nHighestIndex = ClientEntityList().GetHighestEntityIndex();
	for (int i = gpGlobals->maxClients + 1; i <= nHighestIndex; ++i)
	{
		IClientEntity* pClientEnt = ClientEntityList().GetClientEntity(i);
		if (!pClientEnt)
			continue;

		C_BaseEntity* pEnt = pClientEnt->GetBaseEntity();
		if (!pEnt || pEnt->IsDormant())
			continue;

		const char* pszClass = pEnt->GetClassname();
		if (!pszClass)
			continue;

		if (FStrEq(pszClass, "env_particlesmokegrenade") || FStrEq(pszClass, "C_ParticleSmokeGrenade"))
		{
			Vector vecSmokeCenter = pEnt->GetAbsOrigin();
			vecSmokeCenter.z += 48.0f;

			float flDistSqr = CalcDistanceSqrToLineSegment(vecSmokeCenter, vecStart, vecEnd);
			if (flDistSqr <= flSmokeRadiusSqr)
				return true;
		}
	}

	return false;
}

static bool IsTargetVisible(C_BasePlayer* pLocal, C_BasePlayer* pTarget, const Vector& vecStart, const Vector& vecEnd)
{
	if (IsLineBlockedBySmoke(vecStart, vecEnd))
		return false;

	trace_t tr;
	Ray_t ray;
	ray.Init(vecStart, vecEnd);

	CTraceFilterSimple traceFilter(pLocal, COLLISION_GROUP_NONE);
	enginetrace->TraceRay(ray, MASK_SHOT | CONTENTS_GRATE, &traceFilter, &tr);

	return (tr.m_pEnt == pTarget || tr.fraction > 0.97f);
}

void CInput::ApplyTouchAimAssist(const QAngle& viewangles, CUserCmd* cmd, float& dx, float& dy)
{
	if (!sv_touch_aimassist.GetBool() || !touch_aimassist.GetBool())
		return;

	if (IsEmulatorOrDesktop() || IsHardwareMouseActive())
		return;

	C_BasePlayer* pLocal = C_BasePlayer::GetLocalPlayer();
	if (!pLocal || !pLocal->IsAlive())
		return;

	if (IsPlayerFlashed(pLocal))
		return;

	bool bIsMovingLook = (fabsf(dx) > 0.001f || fabsf(dy) > 0.001f);
	bool bIsAttacking = (cmd->buttons & IN_ATTACK) != 0;

	if (!bIsMovingLook && !bIsAttacking)
		return;

	float flFovScale = gHUD.GetFOVSensitivityAdjust();
	float flMaxFov = touch_aimassist_fov.GetFloat() * flFovScale;
	if (flMaxFov <= 0.1f)
		return;

	Vector vecEyePos = pLocal->EyePosition();
	float flBestFov = flMaxFov;
	QAngle angBestDelta(0, 0, 0);
	bool bFoundTarget = false;

	for (int i = 1; i <= gpGlobals->maxClients; ++i)
	{
		C_BasePlayer* pPlayer = ToBasePlayer(UTIL_PlayerByIndex(i));
		if (!pPlayer || pPlayer == pLocal || !pPlayer->IsAlive() || pPlayer->IsDormant())
			continue;

		if (pPlayer->GetTeamNumber() == pLocal->GetTeamNumber())
			continue;

		Vector vecTargetPos = Lerp(0.65f, pPlayer->WorldSpaceCenter(), pPlayer->EyePosition());

		Vector vecDir = vecTargetPos - vecEyePos;
		VectorNormalize(vecDir);

		QAngle angToTarget;
		VectorAngles(vecDir, angToTarget);

		float flDeltaYaw = AngleNormalize(angToTarget[YAW] - viewangles[YAW]);
		float flDeltaPitch = AngleNormalize(angToTarget[PITCH] - viewangles[PITCH]);

		float flFov = sqrtf(flDeltaYaw * flDeltaYaw + flDeltaPitch * flDeltaPitch);
		if (flFov < flBestFov)
		{
			if (IsTargetVisible(pLocal, pPlayer, vecEyePos, vecTargetPos))
			{
				flBestFov = flFov;
				angBestDelta[YAW] = flDeltaYaw;
				angBestDelta[PITCH] = flDeltaPitch;
				bFoundTarget = true;
			}
		}
	}

	if (!bFoundTarget)
		return;

	float flFactor = clamp(1.0f - (flBestFov / flMaxFov), 0.0f, 1.0f);

	float flFrictionMin = clamp(touch_aimassist_friction.GetFloat(), 0.1f, 1.0f);
	float flFriction = Lerp(flFactor, 1.0f, flFrictionMin);
	dx *= flFriction;
	dy *= flFriction;

	float flMagnetStrength = clamp(touch_aimassist_magnet.GetFloat(), 0.0f, 1.0f) * flFactor * flFovScale;

	float flMaxPull = 1.25f * flFovScale;
	float flPullYaw = clamp(-angBestDelta[YAW] * flMagnetStrength, -flMaxPull, flMaxPull);
	float flPullPitch = clamp(angBestDelta[PITCH] * flMagnetStrength, -flMaxPull, flMaxPull);

	dx += flPullYaw;
	dy += flPullPitch;
}

void CInput::TouchScale(float& dx, float& dy)
{
	dx *= touch_yaw.GetFloat();
	dy *= touch_pitch.GetFloat();

	float sensitivity = touch_sensitivity.GetFloat() * gHUD.GetFOVSensitivityAdjust() * (touch_reverse.GetBool() ? -1.f : 1.f);

	if (touch_enable_accel.GetBool())
	{
		float raw_touch_movement_distance_squared = dx * dx + dy * dy;
		float fExp = MAX(0.0f, (touch_accel.GetFloat() - 1.0f) / 2.0f);
		float accelerated_sensitivity = powf(raw_touch_movement_distance_squared, fExp) * sensitivity;

		dx *= accelerated_sensitivity;
		dy *= accelerated_sensitivity;
	}
	else
	{
		dx *= sensitivity;
		dy *= sensitivity;
	}
}

void CInput::ApplyTouch(QAngle& viewangles, CUserCmd* cmd, float dx, float dy)
{
	viewangles[YAW] = AngleNormalize(viewangles[YAW] - dx);
	viewangles[PITCH] = clamp(viewangles[PITCH] + dy, -89.0f, 89.0f);

	if (dx != 0.0f || dy != 0.0f)
	{
		cmd->mousedx = (short)dx;
		cmd->mousedy = (short)dy;
	}
}

void CInput::TouchMove(CUserCmd* cmd)
{
	QAngle viewangles;
	float dx, dy, side, forward, pitch, yaw;

	engine->GetViewAngles(viewangles);

	view->StopPitchDrift();

	gTouch.GetTouchAccumulators(&side, &forward, &yaw, &pitch);

	// KAC didn't like this and bans
	if (touch_dynamic_speed.GetBool())
	{
		cmd->sidemove -= cl_sidespeed.GetFloat() * side;
		cmd->forwardmove += cl_forwardspeed.GetFloat() * forward;
	}
	else
	{
		float normalizedForward = 0.0f;
		if (forward > 0.3f) normalizedForward = 1.0f;
		if (forward < -0.3f) normalizedForward = -1.0f;

		float normalizedSide = 0.0f;
		if (side > 0.3f) normalizedSide = 1.0f;
		if (side < -0.3f) normalizedSide = -1.0f;

		cmd->sidemove -= cl_sidespeed.GetFloat() * normalizedSide;
		cmd->forwardmove += cl_forwardspeed.GetFloat() * normalizedForward;
	}

	gTouch.GetTouchDelta(yaw, pitch, &dx, &dy);

	if (cmd->mousedx != 0 || cmd->mousedy != 0)
	{
		g_flLastHardwareMouseTime = gpGlobals->curtime;
	}

	TouchScale(dx, dy);

	ApplyTouchAimAssist(viewangles, cmd, dx, dy);

	// Let the client mode at the mouse input before it's used
	g_pClientMode->OverrideMouseInput(&dx, &dy);

	// Add mouse X/Y movement to cmd
	ApplyTouch(viewangles, cmd, dx, dy);

	// Store out the new viewangles.
	engine->SetViewAngles(viewangles);
}
