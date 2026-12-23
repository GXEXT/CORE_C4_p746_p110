#pragma once
#include "GXSecurityILProtocol.h"
namespace GXSecurityILSupervision {
using namespace GXSecurityIL;
enum { MissingHealth=1, StaleProgress=2, EpochRollback=4, IntegrityFailure=8,
       MissingStructural=16 };
struct Watch {
 U32 began,seen[5],progress[5],badProofs,reason,structuralAvailableTick;
 U32 detectorFaultProofs,detectorFaultTick,detectorFaultEpoch;
 bool detectorStopConfirmed;
 Watch():began(0),badProofs(0),reason(0),structuralAvailableTick(0),detectorFaultProofs(0),detectorFaultTick(0),detectorFaultEpoch(0),detectorStopConfirmed(false){memset(seen,0,sizeof(seen));memset(progress,0,sizeof(progress));}
 void Begin(U32 now){began=now;structuralAvailableTick=now;for(unsigned i=0;i<5;++i)progress[i]=now;}
 bool Observe(const Report& r,U32 now,U32 graceMs,U32 structuralStaleMs,U32 threshold,bool requireVmp){
  U32 fault=0;
  // Only authenticated reports reach this watch. Require independent progress
  // and healthy protection, even when RequireVMProtect is disabled for a lab.
  const U32 liveMask=HealthChannel|HealthBridge|HealthIntegrity|HealthVMProtect|HealthEngine;
  const bool peersLive=seen[0]&&seen[3]&&seen[4]&&
   r.channelEpoch>seen[0]&&r.bridgeEpoch>seen[3]&&r.integrityEpoch>seen[4]&&
   (r.health&liveMask)==liveMask&&r.integrityFlags==0;
  const bool workerStale=r.workerEpoch==seen[1]&&U32(now-progress[1])>=90000;
  const bool workerBad=!(r.health&HealthDetector)||workerStale;
  if(U32(now-began)>=graceMs&&peersLive&&workerBad&&seen[1]&&r.workerEpoch>=seen[1]){
   if(!detectorFaultProofs||r.workerEpoch!=detectorFaultEpoch){
    detectorFaultProofs=1;detectorFaultTick=now;detectorFaultEpoch=r.workerEpoch;
   }else if(detectorFaultProofs!=0xffffffffu)++detectorFaultProofs;
   const U32 needed=threshold<2?2:threshold;
   if(detectorFaultProofs>=needed&&U32(now-detectorFaultTick)>=30000)detectorStopConfirmed=true;
  }else detectorFaultProofs=0;
  const U32 values[5]={r.channelEpoch,r.workerEpoch,r.structuralEpoch,r.bridgeEpoch,r.integrityEpoch};
  for(unsigned i=0;i<5;++i){
   if(values[i]&&(!seen[i]||values[i]>seen[i])){seen[i]=values[i];progress[i]=now;}
   else if(values[i]<seen[i])fault|=EpochRollback;
   U32 limit=i==2?structuralStaleMs:90000;
   if(U32(now-progress[i])>=limit)fault|=StaleProgress;
  }
  U32 required=HealthChannel|HealthDetector|HealthStructural|HealthBridge|HealthEngine;
  if(requireVmp)required|=HealthIntegrity|HealthVMProtect;
  if((r.health&required)!=required)fault|=MissingHealth;
  if(r.integrityFlags&IntegrityChanged)fault|=IntegrityFailure;
  // Unavailable is not a clean result, but may be transient while scanning or
  // rebuilding network roots. Bound it by the last authenticated available
  // result, not by two proofs or a resettable first-missing timestamp.
  if(r.available&AvailableStructural)structuralAvailableTick=now;
  else if(U32(now-structuralAvailableTick)>=structuralStaleMs)fault|=MissingStructural;
  if(U32(now-began)<graceMs){badProofs=0;reason=0;return false;}
  reason=fault;if(!fault){badProofs=0;return false;}
  if(badProofs!=0xffffffffu)++badProofs;
  return badProofs>=threshold;
 }
};
}
