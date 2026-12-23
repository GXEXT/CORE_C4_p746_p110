#pragma once

#include <windows.h>

class CUserSocket;

#define GX_AB_CUSTOM_CHALLENGE_ID        27
#define GX_AB_INLINE_TAG_MAGIC           0x42415847
#define GX_AB_INLINE_TAG_VERSION         1

#define GX_AB_TRUST_NONE                 0
#define GX_AB_TRUST_EXACT                1
#define GX_AB_TRUST_MACRO                2
#define GX_AB_TRUST_INPUT_ONLY           3

#pragma pack(push, 1)
struct GX_AB_PACKET_TAG
{
	DWORD magic;
	DWORD seq;
	DWORD mode;
	DWORD macLo;
	DWORD macHi;
};
#pragma pack(pop)

enum GX_AB_VERIFY_RESULT
{
	GX_AB_VERIFY_OK = 0,
	GX_AB_VERIFY_NOT_PROTECTED,
	GX_AB_VERIFY_NO_SESSION,
	GX_AB_VERIFY_MISSING_TAG,
	GX_AB_VERIFY_BAD_MAGIC,
	GX_AB_VERIFY_BAD_MODE,
	GX_AB_VERIFY_REPLAY,
	GX_AB_VERIFY_BAD_MAC,
	GX_AB_VERIFY_BAD_PACKET
};

class CGXAntiBotServer
{
	BOOL m_Enabled;
	BOOL m_AuditOnly;
	BOOL m_KickOnFail;
	BOOL m_RejectTrustNone;
	BOOL m_LogSuccess;
	BOOL m_LogFailure;
	UINT m_MaxFails;

	DWORD Rotl32(DWORD value, int bits) const;
	DWORD Mix32(DWORD hash, DWORD value) const;
	void BuildSessionKeys(DWORD requestId, DWORD nonceLo, DWORD nonceHi, DWORD& keyLo, DWORD& keyHi) const;
	void GenerateChallenge(DWORD& requestId, DWORD& nonceLo, DWORD& nonceHi) const;
	const char* ResultName(GX_AB_VERIFY_RESULT result) const;

public:
	CGXAntiBotServer();

	void LoadINI();
	BOOL IsEnabled() const { return m_Enabled; }
	BOOL IsAuditOnly() const { return m_AuditOnly; }

	// Llamar desde EnterWorld: g_CliExt.SendAntiBotChallenge(pUser->pSocket);
	void SendChallenge(CUserSocket* pSocket);

	// Devuelve false cuando el paquete debe ser descartado.
	// Se llama una sola vez desde PacketHandler::HandleUserPacket.
	bool ValidatePacket(CUserSocket* pSocket, BYTE opcode, const unsigned char* packet);
};

extern CGXAntiBotServer g_GXAntiBotServer;
