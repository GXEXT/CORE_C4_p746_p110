#pragma once

#include "StdAfx.h"
#include "CliExt.h"

#define GX_PACKET_CLIENT_UPDATER 26

enum GX_CLIENT_UPDATER_CMD
{
	GX_UPDATER_CHECK       = 1,
	GX_UPDATER_CHECK_REPLY = 2,
	GX_UPDATER_BEGIN       = 3,
	GX_UPDATER_CHUNK       = 4,
	GX_UPDATER_END         = 5,
	GX_UPDATER_ABORT       = 6,
	GX_UPDATER_PLAN        = 7,
	GX_UPDATER_ACK         = 8,
	GX_UPDATER_HTTP_FILE   = 9,
	GX_UPDATER_HTTP_RESULT = 10
};

#define GX_UPDATER_FLAG_NONE             0x00000000
#define GX_UPDATER_FLAG_REQUIRE_RESTART  0x00000001
#define GX_UPDATER_FLAG_SILENT           0x00000002

#define GX_UPDATER_CHUNK_SIZE            6000
#define GX_UPDATER_SEND_INTERVAL_MS      40
#define GX_UPDATER_CHECK_TIMEOUT_MS      60000

#define GX_UPDATER_MAX_IN_FLIGHT_BYTES          (2 * 1024 * 1024)
#define GX_UPDATER_CLIENT_ACK_INTERVAL      (64 * 1024)

#define GX_UPDATER_PENDING_WRITE_PAUSE_BYTES    (2 * 1024 * 1024)
#define GX_UPDATER_PENDING_WRITE_RESUME_BYTES   (1 * 1024 * 1024)

void GX_ClientUpdaterServer_Init();
void GX_ClientUpdaterServer_Reload();
void GX_ClientUpdaterServer_SetEnabled(BOOL enabled);
BOOL GX_ClientUpdaterServer_IsEnabled();
void GX_ClientUpdaterServer_Timer(CUserSocket* pSocket);
void GX_ClientUpdaterServer_Cleanup(CUserSocket* pSocket);

bool CPHClientUpdaterPacket(CUserSocket* pSocket, const unsigned char* packet);