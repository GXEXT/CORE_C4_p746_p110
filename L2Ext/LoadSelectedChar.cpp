#include "StdAfx.h"
#include "LevelUP.h"
#include "MultiProtocol.h"
#include "Packets.h"
#include "SubStack.h"
#include "OfflineShopRestore.h"

void CPacketFix::LoadCharSelectedPacket(CUserSocket *pSocket, const char *format, ...)
{
	CPacket packet;
	va_list va;
	va_start(va, format);
/* c */packet.WriteC(va_arg(va, unsigned char));
/* S */packet.WriteS(va_arg(va, PWCHAR));
		UINT charId = va_arg(va, UINT);
/* d */packet.WriteD(charId);
/* S */packet.WriteS(va_arg(va, PWCHAR));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));

		UINT baseClass = va_arg(va, UINT);
		if(g_SubStack.IsEnabled())
		{
			UINT charIndex = UINT_MAX;
			for(UINT n=0;n<7;n++)
			{
				if(pSocket->characterDBID[n] == charId)
				{
					charIndex = n;
					break;
				}
			}
			if(charIndex != UINT_MAX && charIndex < 7)
			{
				if(pSocket->pED->baseClass[charIndex] != UINT_MAX)
				{
					baseClass = pSocket->pED->baseClass[charIndex];
				}
			}
		}

/* d */packet.WriteD(baseClass);

/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* f */packet.WriteF(va_arg(va, double));
/* f */packet.WriteF(va_arg(va, double));
if(MultiProtocol::Classic(pSocket))
    {
        packet.WriteQ(va_arg(va,UINT)); // SP
        packet.WriteQ(CL2LevelUP::GetExperience(va_arg(va,INT32)));
        packet.WriteD(va_arg(va,UINT)); // level
        packet.WriteD(0-va_arg(va,UINT)); // reputation
        packet.WriteD(va_arg(va,UINT)); // PK
        packet.WriteD(L2Server::GetL2Time());
        packet.WriteD(0); packet.WriteD(baseClass);
        for(int i=0;i<21;++i) packet.WriteD(0);
        va_end(va);
        pSocket->Send("b",(int)packet.GetSize(),packet.GetBuff());
        return;
    }
    /* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteQ(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */UINT nTime = (va_arg(va, UINT));
		packet.WriteD(L2Server::GetL2Time());
/* d */packet.WriteD(va_arg(va, UINT));
/*BuffSize*/ UINT nBuffSize = va_arg(va, UINT);
/*b*/ char *szPrivilege = va_arg(va, char*);
		packet.WriteD(0);
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
/* d */packet.WriteD(va_arg(va, UINT));
	va_end(va);
	

	if (pSocket->pED->is_osr || pSocket->pED->is_osr_buff)
	{
	//	g_OfflineShopRestore.OnLoadSelectedCharacterPacket2(pSocket);
	}
	else
	{
		pSocket->Send("b", packet.GetSize(), packet.GetBuff());

	}

	//pSocket->Send("b", packet.GetSize(), packet.GetBuff());
}
