#include "stdafx.h"
#include "GXSecurityILServer.h"
#include "UserSocket.h"
#include "User.h"
#include "GXSecurityILBanStore.h"
#include "OfflineShop.h"
#include "CliExt.h"

namespace GXSecurityILServer
{
    using namespace GXSecurityIL;

    namespace
    {
        bool enabled = false, lab = true, initialized = false;
        U32 action = 0, delayMin = 480, delayMax = 900;
        bool supervise = false, requireVmp = true, banDetectorStop = true;
        U32 startupMs = 120000, proofTimeoutMs = 90000, healthGraceMs = 120000, structuralStaleMs = 180000,
            healthThreshold = 2;
        U32 durations[6] = {900, 3600, 43200, 432000, 1296000, 2592000};
        // Process lifetime: socket state destructors may execute during static teardown.
        GXSecurityILBan::Store *bans = 0;
        const char *Policy()
        {
            return action == 2 ? "TEMP_BAN_KICK" : action == 1 ? "KICK" : "LOG_ONLY";
        }

        U32 Config(const wchar_t *key, U32 value, U32 low, U32 high)
        {
            U32 n = GetPrivateProfileIntW(L"GXSecurityIL", key, int(value), L".\\GXSecurityIL.ini");
            if (n > 0x7fffffffu)
                return value; // Negative INI values must not become huge penalties.
            return n < low ? low : (n > high ? high : n);
        }

        void CopyName(wchar_t *destination, unsigned capacity, const wchar_t *source, unsigned sourceCapacity)
        {
            unsigned length = 0;
            while (length + 1 < capacity && length < sourceCapacity && source[length])
            {
                destination[length] = source[length];
                ++length;
            }
            destination[length] = 0;
        }

        void CaptureAccountName(State &s, CUserSocket *socket)
        {
            if (socket && U32(socket->accountId) == s.binding.account)
            {
                CopyName(s.accountName, 33, socket->accountName,
                         sizeof(socket->accountName) / sizeof(socket->accountName[0]));
            }
        }

        void ApplyPenalty(State &s, const char *trigger, CUserSocket *socket = 0)
        {
            if (!s.penaltyScheduled || s.penaltyExecuted)
                return;
            s.penaltyExecuted = true;
            if (action != 2 || !bans)
                return;
            GXSecurityILBan::Identity id;
            if (!id.Build(s.identity))
            {
                g_Log.Add(CLog::Blue,
                          "[GXSecurityIL] TEMP_BAN_FAILED account[%u] reason[IDENTITY_HASH_UNAVAILABLE]",
                          s.binding.account);
                return;
            }
            GXSecurityILBan::Metadata metadata;
            memset(&metadata, 0, sizeof(metadata));
            CaptureAccountName(s, socket);
            metadata.accountId = s.binding.account;
            CopyName(metadata.accountName, 33, s.accountName, 33);
            CopyName(metadata.reason, 65,
                     s.penaltyDetectorStop ? L"AUTHENTICATED_DETECTOR_STOP"
                                          : L"AUTHENTICATED_STRUCTURAL_CONFIRMATION", 65);
            // Resolve the character only at sanction time. Account-only penalties must
            // never inherit the last character from a previous EnterWorld session.
            if (socket && U32(socket->accountId) == s.binding.account)
            {
                User *user = socket->GetUser();
                if (user && user->pSD)
                {
                    metadata.characterId = user->nDBID;
                    CopyName(metadata.characterName, 33, user->pSD->wszName,
                             sizeof(user->pSD->wszName) / sizeof(user->pSD->wszName[0]));
                }
            }
            const GXSecurityILBan::Result r = bans->Apply(id, GXSecurityILBan::Now(), durations, metadata);
            g_Log.Add(
                CLog::Blue,
                "[GXSecurityIL] %s account[%u] strike[%u] durationSec[%u] persisted[%u] reused[%u] trigger[%s] reason[%s]",
                r.queued ? "TEMP_BAN_QUEUED" : "TEMP_BAN_QUEUE_FAILED",
                s.binding.account,
                r.strike,
                r.duration,
                r.persisted ? 1 : 0,
                r.reused ? 1 : 0,
                trigger,
                s.penaltyDetectorStop ? "AUTHENTICATED_DETECTOR_STOP" : "AUTHENTICATED_STRUCTURAL_CONFIRMATION");
            if (!r.queued)
                g_Log.Add(CLog::Blue,
                          "[GXSecurityIL] BAN_PERSISTENCE_QUEUE_FAILED account[%u] scope[PROCESS_ONLY]",
                          s.binding.account);
        }

        void Schedule(State &s, const Report &r)
        {
            // Only Structural is validated on this exact Engine. RAW-only confirmations
            // remain diagnostic until independently validated; SEND is not required.
            if (!action || s.penaltyScheduled || s.banBlocked || r.state != Confirmed ||
                !(r.available & AvailableStructural) || (r.evidence & StructuralRequired) != StructuralRequired)
                return;
            U32 random = 0;
            Random((Byte *)&random, sizeof(random));
            s.delayMs = (delayMin + random % (delayMax - delayMin + 1)) * 1000;
            s.scheduledTick = GetTickCount();
            s.penaltyScheduled = true;
            g_Log.Add(CLog::Blue,
                      "[GXSecurityIL] ENFORCEMENT_SCHEDULED account[%u] evidence[%08X] delaySec[%u] action[%s]",
                      s.binding.account,
                      r.evidence,
                      s.delayMs / 1000,
                      Policy());
        }

        void ScheduleDetectorStop(State &s)
        {
            if (!banDetectorStop || action != 2 || !s.identityVerified || !s.healthWatch.detectorStopConfirmed ||
                s.penaltyScheduled || s.banBlocked)
                return;
            s.penaltyScheduled = true;
            s.penaltyDetectorStop = true;
            s.scheduledTick = GetTickCount();
            s.delayMs = 0;
            g_Log.Add(
                CLog::Blue,
                "[GXSecurityIL] DETECTOR_STOP_CONFIRMED account[%u] proofs[%u] workerEpoch[%u] action[TEMP_BAN_KICK]",
                s.binding.account,
                s.healthWatch.detectorFaultProofs,
                s.healthWatch.detectorFaultEpoch);
            g_Log.Add(
                CLog::Blue,
                "[GXSecurityIL] ENFORCEMENT_SCHEDULED account[%u] reason[AUTHENTICATED_DETECTOR_STOP] delaySec[0] action[TEMP_BAN_KICK]",
                s.binding.account);
        }

        struct Lock
        {
            CRITICAL_SECTION *p;
            Lock(State &s) : p(&s.cs)
            {
                EnterCriticalSection(p);
            }
            ~Lock()
            {
                LeaveCriticalSection(p);
            }
        };

        void Log(CUserSocket *socket, State &s, const char *event)
        {
            if (s.errors++ < 8 || strstr(event, "TIMEOUT"))
                g_Log.Add(
                    CLog::Blue, "[GXSecurityIL] account[%u] event[%s] stage[%u]", socket->accountId, event, s.stage);
        }

        void Hex(const Byte *p, char *out)
        {
            static const char h[] = "0123456789abcdef";
            for (int i = 0; i < 32; ++i)
            {
                out[2 * i] = h[p[i] >> 4];
                out[2 * i + 1] = h[p[i] & 15];
            }
            out[64] = 0;
        }

        void Accept(CUserSocket *socket, State &s, const Bytes &wire)
        {
            if (U32(socket->accountId) != s.binding.account)
            {
                Log(socket, s, "ACCOUNT_BINDING_REJECTED");
                return;
            }
            Bytes p;
            if (s.stage == 1)
            {
                Keys boot;
                if (!Bootstrap(C2S, boot) || !Open(boot, ClientHello, C2S, s.binding.sid, 0, wire.data, wire.size, p) ||
                    p.size != 36 || Read32(p.data) != s.binding.account ||
                    !Equal(p.data + 4, s.binding.serverNonce, 16))
                {
                    Log(socket, s, "CLIENT_HELLO_REJECTED");
                    return;
                }
                Binding candidate = s.binding;
                memcpy(candidate.clientNonce, p.data + 20, 16);
                Keys in, out;
                if (!Derive(candidate, C2S, in) || !Derive(candidate, S2C, out))
                {
                    Log(socket, s, "KDF_UNAVAILABLE");
                    return;
                }
                s.binding = candidate;
                s.incoming = in;
                s.outgoing = out;
                s.stage = 2;
                s.lastTick = GetTickCount();
                return;
            }
            if (s.stage != 2 && s.stage != 4)
            {
                Log(socket, s, "UNEXPECTED_FRAME");
                return;
            }
            if (wire.size < 96)
            {
                Log(socket, s, "FRAME_LENGTH_REJECTED");
                return;
            }
            if (!Equal(wire.data + 8, s.binding.sid, 16))
            {
                Log(socket, s, "FRAME_SESSION_REJECTED");
                return;
            }
            if (!NextSequence(s.rx, Read32(wire.data + 24)))
            {
                Log(socket, s, "FRAME_SEQUENCE_REJECTED");
                return;
            }
            if (!Open(
                    s.incoming, s.stage == 2 ? Identity : Proof, C2S, s.binding.sid, s.rx + 1, wire.data, wire.size, p))
            {
                Log(socket, s, "FRAME_AUTH_OR_FORMAT_REJECTED");
                return;
            }
            if (s.stage == 2)
            {
                Device d;
                if (p.size != sizeof(d))
                {
                    Log(socket, s, "IDENTITY_SIZE_REJECTED");
                    return;
                }
                memcpy(&d, p.data, sizeof(d));
                if (!CheckDevice(s.binding, d))
                {
                    Log(socket, s, "IDENTITY_SIGNATURE_REJECTED");
                    return;
                }
                Byte primary[32], a[32], b[32];
                U32 confidence = 0;
                if (!PrimaryKey(d, primary))
                {
                    Log(socket, s, "IDENTITY_HASH_UNAVAILABLE");
                    return;
                }
                bool recovery = RecoveryKeys(d, a, b, confidence);
                s.identity = d;
                s.identityVerified = true;
                ++s.rx;
                s.stage = 3;
                s.lastTick = GetTickCount() - 30000;
                char key[65], axisA[65], axisB[65];
                Hex(primary, key);
                Hex(a, axisA);
                Hex(b, axisB);

				if (lab)
				{
					g_Log.Add(
						CLog::Blue,
						"[GXSecurityIL] IDENTITY_VERIFIED account[%u] keyType[%u] mask[%u] primary[%s] recovery[%u] confidence[%u] A[%s] B[%s]",
						socket->accountId,
						d.keyType,
						d.mask,
						key,
						recovery ? 1 : 0,
						confidence,
						axisA,
						axisB);
				}

                if (action == 2 && bans)
                {
                    GXSecurityILBan::Identity id;
                    U32 remaining = 0;
                    if (id.Build(d) && bans->Active(id, GXSecurityILBan::Now(), remaining))
                    {
                        s.banBlocked = true;
                        s.stage = 5;
                        g_Log.Add(CLog::Blue,
                                  "[GXSecurityIL] BAN_REENTRY_BLOCKED account[%u] remainingSec[%u]",
                                  s.binding.account,
                                  remaining);
                    }
                }
            }
            else
            {
                Report r;
                if (p.size != sizeof(r))
                {
                    Log(socket, s, "PROOF_SIZE_REJECTED");
                    return;
                }
                memcpy(&r, p.data, sizeof(r));
                if (!CheckReport(s.binding, s.identity, s.challenge, r, s.heartbeat))
                {
                    Log(socket, s, "PROOF_SIGNATURE_OR_BINDING_REJECTED");
                    return;
                }
                if (r.epoch < s.detectorEpoch)
                {
                    Log(socket, s, "DETECTOR_EPOCH_REPLAY_REJECTED");
                    return;
                }
                bool newlyConfirmed = !s.confirmedLatch && r.state == Confirmed;
                bool changed = s.detectorState != r.state || s.detectorAvailable != r.available ||
                               (r.state == Confirmed && (r.evidence & ~s.latchedEvidence));
                ++s.rx;
                s.heartbeat = r.heartbeat;
                s.stage = 3;
                s.lastTick = GetTickCount();
                ++s.acceptedProofs;
                s.detectorEpoch = r.epoch;
                s.detectorState = r.state;
                s.detectorAvailable = r.available;
                if (r.state == Confirmed)
                {
                    s.confirmedLatch = true;
                    s.latchedEvidence |= r.evidence;
                }
                Schedule(s, r);
                if (supervise)
                {
                    bool fault = s.healthWatch.Observe(
                        r, GetTickCount(), healthGraceMs, structuralStaleMs, healthThreshold, requireVmp);
                    if (fault)
                    {
                        s.supervisionFault = s.healthWatch.reason;
                        g_Log.Add(
                            CLog::Blue,
                            "[GXSecurityIL] SUPERVISION_FAILED account[%u] reasonMask[%08X] health[%08X] integrity[%08X] badProofs[%u] action[%s] lastAvailableAgeMs[%u] lastScanProgressAgeMs[%u]",
                            s.binding.account,
                            s.supervisionFault,
                            r.health,
                            r.integrityFlags,
                            s.healthWatch.badProofs,
                            action ? "KICK" : "LOG_ONLY",
                            U32(GetTickCount() - s.healthWatch.structuralAvailableTick),
                            U32(GetTickCount() - s.healthWatch.progress[2]));
                    }
                    if (lab)
                        g_Log.Add(
                            CLog::Blue,
                            "[GXSecurityIL] HEALTH_VERIFIED account[%u] health[%08X] epochs[%u/%u/%u/%u/%u] integrity[%08X] badProofs[%u]",
                            s.binding.account,
                            r.health,
                            r.channelEpoch,
                            r.workerEpoch,
                            r.structuralEpoch,
                            r.bridgeEpoch,
                            r.integrityEpoch,
                            r.integrityFlags,
                            s.healthWatch.badProofs);
                    if (lab && !(r.available & AvailableStructural) &&
                        (changed || s.acceptedProofs == 1 || s.healthWatch.badProofs))
                        g_Log.Add(
                            CLog::Blue,
                            "[GXSecurityIL] STRUCTURAL_UNAVAILABLE account[%u] lastAvailableAgeMs[%u] lastScanProgressAgeMs[%u] limitMs[%u]",
                            s.binding.account,
                            U32(GetTickCount() - s.healthWatch.structuralAvailableTick),
                            U32(GetTickCount() - s.healthWatch.progress[2]),
                            structuralStaleMs);
                    ScheduleDetectorStop(s);
                }
                if (newlyConfirmed)
                    g_Log.Add(CLog::Blue,
                              "[GXSecurityIL] DETECTOR_CONFIRMED account[%u] evidence[%08X] epoch[%u] action[%s]",
                              socket->accountId,
                              s.latchedEvidence,
                              s.detectorEpoch,
                              s.penaltyScheduled ? Policy() : "LOG_ONLY");
                if (s.confirmedLatch && r.state != Confirmed)
                    g_Log.Add(
                        CLog::Blue,
                        "[GXSecurityIL] LOWER_REPORT_AFTER_LATCH account[%u] reportedState[%u] retainedEvidence[%08X] action[%s]",
                        socket->accountId,
                        r.state,
                        s.latchedEvidence,
                        Policy());
                if (lab && (changed || newlyConfirmed || s.acceptedProofs == 1 || (s.acceptedProofs % 20) == 0))
                    g_Log.Add(
                        CLog::Blue,
                        "[GXSecurityIL] PROOF_VERIFIED account[%u] heartbeat[%u] detector[%u] availability[%u] evidence[%08X] epoch[%u] latch[%u]",
                        socket->accountId,
                        s.heartbeat,
                        r.state,
                        r.available,
                        r.evidence,
                        r.epoch,
                        s.confirmedLatch ? 1 : 0);
            }
        }
    }

    State::State()
        : stage(0), rx(0), tx(0), heartbeat(0), challengeId(0), lastTick(0), errors(0), acceptedProofs(0),
          detectorEpoch(0), detectorState(Unavailable), detectorAvailable(0), latchedEvidence(0), confirmedLatch(false),
          identityVerified(false), penaltyScheduled(false), penaltyExecuted(false), kickIssued(false),
          banBlocked(false), penaltyDetectorStop(false), scheduledTick(0), delayMs(0), supervisionFault(0),
          helloRetryTick(0), captureCount(0)
    {
        InitializeCriticalSection(&cs);
        memset(&identity, 0, sizeof(identity));
        memset(accountName, 0, sizeof(accountName));
        memset(&challenge, 0, sizeof(challenge));
    }

    State::~State()
    {
        // Close/OnDestructor captures a live User when one still exists. This
        // fallback deliberately uses only the copied account name.
        ApplyPenalty(*this, "DISCONNECT");
        SecureZeroMemory(&incoming, sizeof(incoming));
        SecureZeroMemory(&outgoing, sizeof(outgoing));
        SecureZeroMemory(&identity, sizeof(identity));
        DeleteCriticalSection(&cs);
    }

    void Init()
    {
        if (initialized)
            return;
        initialized = true;
        enabled = Config(L"Enabled", 1, 0, 1) != 0;
        lab = Config(L"LabLogs", 1, 0, 1) != 0;
        action = GetPrivateProfileIntW(L"GXSecurityIL", L"ConfirmedAction", 0, L".\\GXSecurityIL.ini");
        if (action > 2)
            action = 0;
        delayMin = Config(L"EnforcementDelayMinSec", 480, 0, 86400);
        delayMax = Config(L"EnforcementDelayMaxSec", 900, delayMin, 86400);
        if (delayMax < delayMin)
            delayMax = delayMin;
        supervise = Config(L"SupervisionEnabled", 1, 0, 1) != 0;
        requireVmp = Config(L"RequireVMProtect", 1, 0, 1) != 0;
        banDetectorStop = Config(L"BanOnDetectorStop", 1, 0, 1) != 0;
        startupMs = Config(L"StartupTimeoutSec", 120, 30, 600) * 1000;
        proofTimeoutMs = Config(L"ProofTimeoutSec", 90, 30, 600) * 1000;
        healthGraceMs = Config(L"HealthGraceSec", 120, 30, 600) * 1000;
        structuralStaleMs = Config(L"StructuralStaleSec", 180, 60, 600) * 1000;
        healthThreshold = Config(L"HealthFailureThreshold", 2, 1, 10);
        const wchar_t *keys[6] = {L"TempBanStage1Sec",
                                  L"TempBanStage2Sec",
                                  L"TempBanStage3Sec",
                                  L"TempBanStage4Sec",
                                  L"TempBanStage5Sec",
                                  L"TempBanStage6Sec"};
        for (unsigned i = 0; i < 6; ++i)
            durations[i] = Config(keys[i], durations[i], 60, 31536000);
        if (enabled && action == 2)
        {
            bans = new GXSecurityILBan::Store;
            if (!bans->Start())
            {
                g_Log.Add(
                    CLog::Blue,
                    "[GXSecurityIL] BAN_STORE_START_FAILED storage[CACHED_SQL] admissions[BLOCKED_UNTIL_READY]");
            }
        }
        g_Log.Add(
            CLog::Blue,
            "[GXSecurityIL] build[IL_HARDEN5_SQL_BANS_V1] wire[4] dbWire[1] storage[CACHED_SQL] enabled[%u] policy[%s] delaySec[%u-%u] sanctionDetector[STRUCTURAL] SEND_RAW[DIAGNOSTIC_ONLY]",
            enabled ? 1 : 0,
            Policy(),
            delayMin,
            delayMax);
        g_Log.Add(
            CLog::Blue,
            "[GXSecurityIL] supervision[%u] requireVMProtect[%u] startupSec[%u] proofTimeoutSec[%u] healthGraceSec[%u]",
            supervise ? 1 : 0,
            requireVmp ? 1 : 0,
            startupMs / 1000,
            proofTimeoutMs / 1000,
            healthGraceMs / 1000);
        g_Log.Add(CLog::Blue,
                  "[GXSecurityIL] banOnDetectorStop[%u] confirmation[SIGNED_PROGRESS] detectorStopDelaySec[0]",
                  banDetectorStop ? 1 : 0);
    }

    bool ReloadBans()
    {
        if (!enabled || action != 2 || !bans)
        {
            g_Log.Add(CLog::Blue,
                      "[GXSecurityIL] BAN_RELOAD_NOT_AVAILABLE enabled[%u] policy[%s]",
                      enabled ? 1 : 0, Policy());
            return false;
        }
        if (!bans->EnqueueReload())
        {
            g_Log.Add(CLog::Blue,
                      "[GXSecurityIL] BAN_RELOAD_QUEUE_FAILED storage[CACHED_SQL] currentSnapshot[RETAINED]");
            return false;
        }
        return true;
    }

    void BeforeDisconnect(CUserSocket *socket)
    {
        if (!enabled || !socket || !socket->pED)
            return;
        State &s = socket->pED->gxSecurityIL;
        Lock lock(s);
        CaptureAccountName(s, socket);
        ApplyPenalty(s, "DISCONNECT", socket);
    }

    void Capture(CUserSocket *socket, const unsigned char *raw, unsigned size)
    {
        if (!enabled || !socket || !socket->pED || !raw || !size || raw[0] != 0x05)
            return;
        State &s = socket->pED->gxSecurityIL;
        Lock lock(s);
        if (s.captureCount == 8)
        {
            s.captureCount = 0;
            Log(socket, s, "CAPTURE_OVERFLOW");
        }
        CaptureRecord &c = s.captures[s.captureCount++];
        c = CaptureRecord();
        c.dispatch = raw + 1;
        c.shortHeader = size < 5;
        if (c.shortHeader)
            return;
        c.channel = Read32(raw + 1) == CustomId;
        if (!c.channel)
            return;
        // Native assembly appends four legacy checksum bytes. No length from untrusted envelope.
        if (size < 9 || size - 9 > MaxFrame)
            return;
        c.frame.size = size - 9;
        memcpy(c.frame.data, raw + 5, c.frame.size);
    }

    static bool DispatchCaptured(CUserSocket *socket, const unsigned char *packet)
    {
        if (!enabled || !socket || !socket->pED)
            return false;
        State &s = socket->pED->gxSecurityIL;
        Lock lock(s);
        for (unsigned i = 0; i < s.captureCount; ++i)
        {
            if (s.captures[i].dispatch != packet)
                continue;
            CaptureRecord c = s.captures[i];
            for (unsigned j = i + 1; j < s.captureCount; ++j)
                s.captures[j - 1] = s.captures[j];
            --s.captureCount;
            if (c.shortHeader)
            {
                Log(socket, s, "CUSTOM_HEADER_TRUNCATED");
                return true;
            }
            if (!c.channel)
                return false;
            if (!c.frame.size)
            {
                Log(socket, s, "CAPTURE_LENGTH_REJECTED");
                return true;
            }
            Accept(socket, s, c.frame);
            return true;
        }
        // The reserved fallback handler discards channel traffic without captured provenance.
        return false;
    }

    // Send the existing ban dialog before closing. Never call while State::cs is held:
    // CUserSocket::Close invokes BeforeDisconnect and the native socket close path.
    static void ShowBanAndClose(CUserSocket *socket)
    {
        socket->lastUsedPacketID = 0x0E;
        socket->Send("cdSd", 0xF, 0, g_CliExt.GetBannedHtml(), 0);
        socket->Close(L"GXSecurityIL active device ban");
    }

    static bool CloseBlockedSession(CUserSocket *socket)
    {
        if (!enabled || action != 2 || !socket || !socket->pED)
            return false;
        {
            State &s = socket->pED->gxSecurityIL;
            Lock lock(s);
            if (s.kickIssued)
                return true;
            if (!s.banBlocked || !s.identityVerified || s.binding.account != U32(socket->accountId))
                return false;
            s.kickIssued = true;
            s.stage = 5;
            g_Log.Add(CLog::Blue,
                      "[GXSecurityIL] KICK_EXECUTE account[%u] reason[ACTIVE_DEVICE_BAN] admission[IDENTITY]",
                      s.binding.account);
        }
        ShowBanAndClose(socket);
        return true;
    }

    bool TryDispatch(CUserSocket *socket, const unsigned char *packet)
    {
        const bool handled = DispatchCaptured(socket, packet);
        // DispatchCaptured has released State::cs. Reject an already banned device
        // immediately after identity verification, even without User* or a timer tick.
        if (handled)
            CloseBlockedSession(socket);
        return handled;
    }

    bool Discard(CUserSocket *socket, const unsigned char *)
    {
        if (enabled && socket && socket->pED)
        {
            State &s = socket->pED->gxSecurityIL;
            Lock lock(s);
            Log(socket, s, "MISSING_CAPTURE");
        }
        return false;
    }

    static void ChannelTimer(CUserSocket *socket)
    {
        if (!enabled || !socket || !socket->pED || socket->accountId <= 0)
            return;
        State &s = socket->pED->gxSecurityIL;
        Lock lock(s);
        U32 now = GetTickCount();
        Bytes wire;
        if (s.stage == 5)
            return;
        if (s.stage && s.binding.account != U32(socket->accountId))
        {
            Log(socket, s, "ACCOUNT_CHANGED_UNAVAILABLE");
            s.stage = 5;
            return;
        }
        if (s.stage == 0)
        {
            s.healthWatch.Begin(now);
            s.binding.account = socket->accountId;
            CaptureAccountName(s, socket);
            Keys boot;
            Byte hello[20];
            if (!Random(s.binding.sid, 16) || !Random(s.binding.serverNonce, 16) || !Bootstrap(S2C, boot))
            {
                Log(socket, s, "CRYPTO_UNAVAILABLE");
                s.stage = 5;
                return;
            }
            Write32(hello, s.binding.account);
            memcpy(hello + 4, s.binding.serverNonce, 16);
            if (!Seal(boot, ServerHello, S2C, s.binding.sid, 0, hello, sizeof(hello), wire))
            {
                Log(socket, s, "HELLO_SEAL_FAILED");
                s.stage = 5;
                return;
            }
            s.stage = 1;
            s.lastTick = now;
            s.helloRetryTick = now;
        }
        else if (supervise && s.stage == 1 && U32(now - s.helloRetryTick) >= 5000)
        {
            Keys boot;
            Byte hello[20];
            Write32(hello, s.binding.account);
            memcpy(hello + 4, s.binding.serverNonce, 16);
            if (Bootstrap(S2C, boot))
                Seal(boot, ServerHello, S2C, s.binding.sid, 0, hello, sizeof(hello), wire);
            s.helloRetryTick = now;
        }
        else if (s.stage == 3 && U32(now - s.lastTick) >= 30000)
        {
            if (s.tx == 0xffffffffu || s.challengeId == 0xffffffffu || s.heartbeat == 0xffffffffu)
            {
                Log(socket, s, "COUNTER_EXHAUSTED");
                s.stage = 5;
                return;
            }
            Probe q;
            memset(&q, 0, sizeof(q));
            q.id = s.challengeId + 1;
            q.minHeartbeat = s.heartbeat + 1;
            q.minEpoch = s.detectorEpoch;
            if (!Random(q.nonce, 16) ||
                !Seal(s.outgoing, Challenge, S2C, s.binding.sid, s.tx + 1, (Byte *)&q, sizeof(q), wire))
            {
                Log(socket, s, "CHALLENGE_CRYPTO_FAILED");
                s.stage = 5;
                return;
            }
            s.challenge = q;
            ++s.challengeId;
            ++s.tx;
            s.stage = 4;
            s.lastTick = now;
        }
        else if ((s.stage == 1 || s.stage == 2 || s.stage == 4) &&
                 U32(now - s.lastTick) >= (supervise ? (s.identityVerified ? proofTimeoutMs : startupMs) : 60000))
        {
            Log(socket, s, "CHANNEL_TIMEOUT_UNAVAILABLE");
            s.stage = 5;
            return;
        }
        if (wire.size)
            socket->Send("cdb", 0x87, CustomId, wire.size, wire.data);
    }

    void BeginAdmission(CUserSocket *socket)
    {
        // Start at the existing HWID exchange, before character selection. No new
        // packets, detector policy, or behavior for LOG_ONLY / kick-only is introduced.
        if (enabled && action == 2)
            ChannelTimer(socket);
    }

    bool CanSelectCharacter(CUserSocket *socket)
    {
        if (!enabled || action != 2)
            return true;
        if (!socket || !socket->pED)
            return false;
        bool pendingIdentity = false, blocked = false, unavailable = false;
        {
            State &s = socket->pED->gxSecurityIL;
            Lock lock(s);
            if (s.kickIssued)
                return false;
            if (!s.identityVerified || s.binding.account != U32(socket->accountId))
            {
                pendingIdentity = true;
            }
            else if (s.banBlocked)
            {
                blocked = true;
            }
            else if (!bans || !bans->Ready())
            {
                // An unavailable SQL snapshot is not a ban and must not display a
                // false ban dialog, but cannot authorize entry either.
                unavailable = true;
                s.kickIssued = true;
                s.stage = 5;
                g_Log.Add(CLog::Blue,
                          "[GXSecurityIL] KICK_EXECUTE account[%u] reason[BAN_STORE_NOT_READY] admission[CHAR_SELECT] banSource[NONE]",
                          s.binding.account);
            }
            else
            {
                GXSecurityILBan::Identity id;
                U32 remaining = 0;
                if (!id.Build(s.identity))
                    pendingIdentity = true;
                else if (bans->Active(id, GXSecurityILBan::Now(), remaining))
                {
                    s.banBlocked = true;
                    s.stage = 5;
                    blocked = true;
                    g_Log.Add(CLog::Blue,
                              "[GXSecurityIL] BAN_REENTRY_BLOCKED account[%u] remainingSec[%u] admission[CHAR_SELECT]",
                              s.binding.account, remaining);
                }
            }
        }
        if (blocked)
        {
            CloseBlockedSession(socket);
            return false;
        }
        if (unavailable)
        {
            socket->Close(L"GXSecurityIL ban store not ready");
            return false;
        }
        if (pendingIdentity)
        {
            // Do not let a character selection race the authenticated ban lookup.
            // Keep selection available for retry once the ordinary handshake finishes.
            socket->lastUsedPacketID = 0x0E;
            BeginAdmission(socket);
            return false;
        }
        return true;
    }

    bool Timer(CUserSocket *socket)
    {
        if (!enabled || !socket || !socket->pED)
            return false;

		const bool offlineShop = g_OfflineShop.IsOfflineShop(socket);

        bool close = false, bannedClose = false;
        {
            State &s = socket->pED->gxSecurityIL;
            Lock lock(s);
            if (s.kickIssued)
                return true;
            if (action == 2 && bans && !bans->Ready() && s.identityVerified &&
                s.binding.account == U32(socket->accountId))
            {
                // An empty, not-yet-loaded SQL snapshot cannot authorize admission.
                // This condition never creates or schedules a penalty.
                close = true;
                s.kickIssued = true;
                s.stage = 5;
                g_Log.Add(CLog::Blue,
                          "[GXSecurityIL] KICK_EXECUTE account[%u] reason[BAN_STORE_NOT_READY] banSource[NONE]",
                          s.binding.account);
            }
            if (!close && !offlineShop && action && supervise && s.stage &&
                s.binding.account == U32(socket->accountId))
            {
                bool timedOut = U32(GetTickCount() - s.lastTick) >= (s.identityVerified ? proofTimeoutMs : startupMs);
                if (s.supervisionFault || timedOut)
                {
                    close = true;
                    s.kickIssued = true;
                    s.stage = 5;
                    // Native Close can retain socket references. Persist an already authenticated
                    // penalty now, without waiting for State::~State or its deadline.
                    // General supervision faults cannot create a penalty; only authenticated
                    // Structural confirmation or the separately confirmed detector stop can.
                    ApplyPenalty(s,
                                 s.penaltyDetectorStop ? "DETECTOR_STOP"
                                 : s.supervisionFault  ? "CONFIRMED_BEFORE_SUPERVISION_KICK"
                                                       : "CONFIRMED_BEFORE_CHANNEL_TIMEOUT",
                                 socket);
                    g_Log.Add(
                        CLog::Blue,
                        "[GXSecurityIL] KICK_EXECUTE account[%u] reason[%s] reasonMask[%08X] banSource[%s]",
                        s.binding.account,
                        s.supervisionFault ? "SUPERVISION_FAILED" : "CHANNEL_TIMEOUT",
                        s.supervisionFault,
                        (action == 2 && s.penaltyScheduled)
                            ? (s.penaltyDetectorStop ? "AUTHENTICATED_DETECTOR_STOP" : "PRIOR_STRUCTURAL_CONFIRMATION")
                            : "NONE");
                }
            }
            if (!close && action && s.identityVerified && s.binding.account == U32(socket->accountId))
            {
                if (s.penaltyScheduled && U32(GetTickCount() - s.scheduledTick) >= s.delayMs)
                {
                    ApplyPenalty(s, "TIMER", socket);
                    close = true;
                }
                else if (s.banBlocked)
                {
                    close = true;
                }
                else if (action == 2 && bans && !s.penaltyScheduled)
                {
                    GXSecurityILBan::Identity id;
                    U32 remaining = 0;
                    if (id.Build(s.identity) && bans->Active(id, GXSecurityILBan::Now(), remaining))
                    {
                        s.banBlocked = true;
                        close = true;
                        g_Log.Add(CLog::Blue,
                                  "[GXSecurityIL] BAN_ACTIVE_SESSION_BLOCKED account[%u] remainingSec[%u]",
                                  s.binding.account,
                                  remaining);
                    }
                }
                if (close)
                {
                    s.kickIssued = true;
                    s.stage = 5;
                    g_Log.Add(CLog::Blue,
                              "[GXSecurityIL] KICK_EXECUTE account[%u] reason[%s]",
                              s.binding.account,
                              s.banBlocked            ? "ACTIVE_DEVICE_BAN"
                              : s.penaltyDetectorStop ? "AUTHENTICATED_DETECTOR_STOP"
                                                      : "AUTHENTICATED_STRUCTURAL_CONFIRMATION");
                }
            }
            bannedClose = close && s.banBlocked;
        }
        // Never close while holding State::cs, and never dereference state afterwards.
        if (close)
        {
            if (bannedClose)
                ShowBanAndClose(socket);
            else
                socket->Close(L"GXSecurityIL enforcement");
            return true;
        }

		if (!offlineShop)
		{
			ChannelTimer(socket);
		}
        return false;
    }

}
