#pragma once
#include "GXSecurityILProtocol.h"
#include "GXSecurityILSupervision.h"
class CUserSocket;
namespace GXSecurityILServer {
struct CaptureRecord { const unsigned char* dispatch; bool channel,shortHeader; GXSecurityIL::Bytes frame; CaptureRecord():dispatch(0),channel(false),shortHeader(false){} };
struct State {
 CRITICAL_SECTION cs;
 GXSecurityIL::Binding binding;
 GXSecurityIL::Keys incoming,outgoing;
 GXSecurityIL::Device identity;
 wchar_t accountName[33]; // Copied while the socket is live; destructor fallback has no User*.
 GXSecurityIL::Probe challenge;
 GXSecurityIL::U32 stage,rx,tx,heartbeat,challengeId,lastTick,errors,acceptedProofs;
 GXSecurityIL::U32 detectorEpoch,detectorState,detectorAvailable,latchedEvidence;
 bool confirmedLatch; // Monotonic for this socket; authenticated lower reports cannot clear it.
 bool identityVerified,penaltyScheduled,penaltyExecuted,kickIssued,banBlocked;
 bool penaltyDetectorStop; // Authenticated detector loss; not an Adrenaline finding.
 GXSecurityIL::U32 scheduledTick,delayMs;
 GXSecurityILSupervision::Watch healthWatch;
 GXSecurityIL::U32 supervisionFault,helloRetryTick;
 unsigned captureCount;
 CaptureRecord captures[8];
 State();~State();
private: State(const State&);State& operator=(const State&);
};
void Init();
bool ReloadBans();
// Starts the existing identity exchange early; does not change detector policy.
void BeginAdmission(CUserSocket* socket);
// False: selection must stop (identity pending or socket rejected/closed).
// The caller must return immediately; a false result may have closed the socket.
bool CanSelectCharacter(CUserSocket* socket);
void BeforeDisconnect(CUserSocket* socket);
void Capture(CUserSocket* socket,const unsigned char* raw,unsigned size);
bool TryDispatch(CUserSocket* socket,const unsigned char* packet);
bool Discard(CUserSocket* socket,const unsigned char* packet);
// True means close was issued; the caller must return without using the socket.
bool Timer(CUserSocket* socket);
}
