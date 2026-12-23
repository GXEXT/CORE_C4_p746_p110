#include "StdAfx.h"
#include "Geo.h"
#include "DoorData.h"

CGeo* CGeo::GetInstance()
{
    // L2Server owns this aligned slot. Never publish a function-local
    // cached copy: the VC8 lazy-init guard is visible before its value.
    return *reinterpret_cast<CGeo* volatile*>(0x198E7B78);
}

bool CGeo::CanSee(FVector* Pos1, FVector* Pos2)
{
	typedef bool (*f)(CGeo*, FVector*, FVector*);
	CGeo* geo = GetInstance();
	if(geo)
	{
		if(f(0x005CFAC0L)(geo, Pos1, Pos2))
		{
			if(g_DoorData.IsEnabled())
			{
				if(!g_DoorData.CanSee(*Pos1, *Pos2))
				{
					return false;
				}
			}
			return true;
		}
		return false;
	}else
	{
		g_Log.Add(CLog::Error, "[%s] CGeo NULL", __FUNCTION__);
		return true;
	}
};

int CGeo::GetZLoc(int x, int y, int z)
{
	typedef int (*f)(CGeo*, int, int, int);
	CGeo* geo = GetInstance();
	if(geo)
	{
		return f(0x5CC860L)(geo, x, y, z);
	}else
	{
		// The caller supplied a valid fallback height. Keep a single
        // diagnostic in ExtLog if the engine really has no geodata yet.
        static volatile LONG reported = 0;
        if(InterlockedCompareExchange(&reported, 1, 0) == 0)
            g_Logger.Add(L"[CGeo::GetZLoc] Geodata unavailable, retaining input Z. X=%d Y=%d Z=%d", x, y, z);
	}
	return z;
}