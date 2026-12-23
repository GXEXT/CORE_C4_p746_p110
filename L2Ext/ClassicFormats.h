#pragma once
#include "ClassicRequests.h"
#include "ClassicSocial.h"
#include "ClassicWorld.h"
#include "ClassicExtras.h"
#include "ClassicExtended.h"
#include "ClassicPledge.h"
#include "ClassicWorkshop.h"
#include "ClassicInspection.h"

namespace Wire110
{
    typedef bool (*FormatFn)(int,Reader&,Writer&,const Context&);
    inline FormatFn Layout(int id)
    {
        switch(id)
        {
        case 0x10:case 0x11:case 0x1e:case 0x20:case 0x21:case 0x41:
        case 0x42:case 0x74:case 0x94:case 0x95:case 0x9a:case 0x9b:
        case 0xb2:case 0xb3:case 0xb7:case 0xb8:case 0xc3:case 0xd0:
        case 0xe8:case 0xe9:case 0xef:
            return &Economy;
        case 0x3a:case 0x4e:case 0x4f:case 0x52:case 0x6c:case 0x7a:
        case 0x7d:case 0x83:case 0x96:case 0xa8:case 0xae:case 0xcd:
        case 0xce:case 0xee:
            return &Social;
        case 0x58:case 0x6d:case 0x76:case 0x80:case 0x8a:case 0x8b:
        case 0xf4:
            return &Skills;
        case 0x0b:case 0x0c:case 0x29:case 0x2a:case 0x4c:case 0x4d:
        case 0x62:case 0x63:case 0x86:case 0x98:case 0x99:case 0xa0:
        case 0xa6:case 0xc7:case 0xdd:case 0xf5:
            return &World;
        case 0x64:case 0x6e:case 0xb0:case 0xb1:case 0xb5:case 0xd8:
        case 0xd9:case 0xda:case 0xe2:case 0xe3:case 0xe4:case 0xe5:
        case 0xe6:case 0xe7:case 0xea:
            return &Extra;
        case 0xfe:
            return &ExLayout;
        case 0x53:case 0x54:case 0x55:case 0x88:case 0x90:
            return &ClanRoster;
        case 0x81:
            return &Result;
        case 0x8f:case 0x91:
            return &Inspection;
        default:return 0;
        }
    }
}
