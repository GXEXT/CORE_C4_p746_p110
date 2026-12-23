
#include "stdafx.h"
#include "Compiler.h"
#include "Utils.h"
#include "Log.h"
#include <vector>
#include <fstream>

#include <Shellapi.h>


// Compiler_C4_BaseTypeInit_Fix.cpp
// Fix base para usar el compilador NASC C4 embebido en l2npc.exe.
// NO parchea operadores. NO toca sub_4067F0.
// Solamente inicializa la tabla global de tipos que el compiler usa para decidir fetch_i/fetch_i4/fetch_f/fetch_d.
//
// Problema observado:
//   Sin inicializar qword_20FA648/640/638/630/628, todos quedan en 0.
//   Entonces comparaciones como qword_20FA630 == qword_20FA640 dan true y el compiler emite fetch_f donde debe emitir fetch_i.
//
// Integracion recomendada:
//   1) Quitar todos los CompilerC4Fixes vXX.
//   2) En Compiler::Compile(), llamar CompilerC4BaseFix::EnsureTypeSystem(); ANTES de load pch db 0x5B2AC0.
//   3) Mantener la linea del lexer mode:
//        *reinterpret_cast<UINT32*>(reinterpret_cast<char*>(&parser) + 0x110) = 4;
//      porque sin eso el lexer queda en estado 0 y no procesa el NASC.

namespace CompilerC4BaseFix
{
    static const UINT64 INIT_SCRIPT_TYPES_ADDR   = 0x00000000005F80E0ULL; // sub_5F80E0

    static const UINT64 TYPE_STRING_QWORD_ADDR   = 0x00000000020FA628ULL;
    static const UINT64 TYPE_CLASS_QWORD_ADDR    = 0x00000000020FA630ULL;
    static const UINT64 TYPE_DOUBLE_QWORD_ADDR   = 0x00000000020FA638ULL;
    static const UINT64 TYPE_FLOAT_QWORD_ADDR    = 0x00000000020FA640ULL;
    static const UINT64 TYPE_INT_QWORD_ADDR      = 0x00000000020FA648ULL;
    static const UINT64 TYPE_BOOL_QWORD_ADDR     = 0x00000000020FA650ULL;

    typedef void* (__fastcall *InitScriptTypesFn)();

    static bool s_done = false;

    static UINT64 SafeReadQword(UINT64 address)
    {
        __try { return *reinterpret_cast<UINT64*>(address); }
        __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }

    static void Debug(const wchar_t* text)
    {
        OutputDebugStringW(text);
        OutputDebugStringW(L"\r\n");

        FILE* f = 0;
        _wfopen_s(&f, L"CompilerC4BaseFix.log", L"ab");
        if (f)
        {
            fwprintf(f, L"%s\r\n", text);
            fclose(f);
        }
    }

    static void LogTypes(const wchar_t* prefix)
    {
        wchar_t b[1024];
        wsprintfW(
            b,
            L"%s bool=%p int=%p float=%p double=%p class=%p string=%p",
            prefix,
            (void*)SafeReadQword(TYPE_BOOL_QWORD_ADDR),
            (void*)SafeReadQword(TYPE_INT_QWORD_ADDR),
            (void*)SafeReadQword(TYPE_FLOAT_QWORD_ADDR),
            (void*)SafeReadQword(TYPE_DOUBLE_QWORD_ADDR),
            (void*)SafeReadQword(TYPE_CLASS_QWORD_ADDR),
            (void*)SafeReadQword(TYPE_STRING_QWORD_ADDR)
        );
        Debug(b);
    }

    bool AreTypesReady()
    {
        const UINT64 tBool   = SafeReadQword(TYPE_BOOL_QWORD_ADDR);
        const UINT64 tInt    = SafeReadQword(TYPE_INT_QWORD_ADDR);
        const UINT64 tFloat  = SafeReadQword(TYPE_FLOAT_QWORD_ADDR);
        const UINT64 tDouble = SafeReadQword(TYPE_DOUBLE_QWORD_ADDR);
        const UINT64 tClass  = SafeReadQword(TYPE_CLASS_QWORD_ADDR);
        const UINT64 tString = SafeReadQword(TYPE_STRING_QWORD_ADDR);

        if (!tBool || !tInt || !tFloat || !tDouble || !tClass || !tString)
            return false;

        // Tienen que ser objetos distintos. Si todos son 0, o alguno quedó igual a otro,
        // case 114 vuelve a elegir fetch_f/fetch_d/fetch_i4 mal.
        if (tInt == tFloat || tInt == tDouble || tInt == tClass || tInt == tString)
            return false;
        if (tFloat == tDouble || tFloat == tClass || tFloat == tString)
            return false;
        if (tDouble == tClass || tDouble == tString)
            return false;
        if (tClass == tString)
            return false;

        return true;
    }

    void EnsureTypeSystem()
    {
        if (s_done && AreTypesReady())
            return;

        LogTypes(L"CompilerC4BaseFix BEFORE");

        if (!AreTypesReady())
        {
            __try
            {
                InitScriptTypesFn InitTypes = reinterpret_cast<InitScriptTypesFn>(INIT_SCRIPT_TYPES_ADDR);
                InitTypes();
            }
            __except(EXCEPTION_EXECUTE_HANDLER)
            {
                Debug(L"CompilerC4BaseFix ERROR: excepcion llamando sub_5F80E0");
            }
        }

        LogTypes(L"CompilerC4BaseFix AFTER ");

        if (AreTypesReady())
        {
            s_done = true;
            Debug(L"CompilerC4BaseFix OK: tipos script inicializados.");
        }
        else
        {
            Debug(L"CompilerC4BaseFix ERROR: tipos script siguen invalidos.");
        }
    }
}










namespace CompilerC4PledgeResolverFix
{
    static const UINT64 RESOLVE_PLEDGE_MEMBER_ADDR = 0x0000000000430AF0ULL; // sub_430AF0
    static const UINT64 FALLBACK_MEMBER_ADDR       = 0x0000000000431E20ULL; // sub_431E20, id/x/y/z fallback

    struct MemberResolveResult
    {
        UINT64 offset;
        UINT64 type;
    };

    typedef MemberResolveResult* (__fastcall *FallbackMemberFn)(void* self, MemberResolveResult* out, const wchar_t* name);

    static UINT64 ReadQword(UINT64 address)
    {
        __try { return *reinterpret_cast<UINT64*>(address); }
        __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }

    static bool Eq(const wchar_t* a, const wchar_t* b)
    {
        return (a && b && wcscmp(a, b) == 0);
    }

    static MemberResolveResult* Set(MemberResolveResult* out, UINT32 offset, UINT64 type)
    {
        if (out)
        {
            out->offset = static_cast<UINT64>(offset);
            out->type = type;
        }
        return out;
    }

    static MemberResolveResult* Unknown(MemberResolveResult* out)
    {
        if (out)
        {
            out->offset = 0xFFFFFFFFULL;
            out->type = 0;
        }
        return out;
    }

    MemberResolveResult* __fastcall ResolvePledgeMember(void* self, MemberResolveResult* out, const wchar_t* name)
    {
        if (!name)
            return Unknown(out);

        // Por seguridad: este hook puede ejecutarse durante load pch/compile.
        CompilerC4BaseFix::EnsureTypeSystem();

        const UINT64 tString = ReadQword(CompilerC4BaseFix::TYPE_STRING_QWORD_ADDR);
        const UINT64 tInt    = ReadQword(CompilerC4BaseFix::TYPE_INT_QWORD_ADDR);

        // Campos originales de CPledgeSharedData / pledge.
        if (Eq(name, L"m_nDbId") || Eq(name, L"id"))
            return Set(out, 0x0064, tInt);

        if (Eq(name, L"m_sPledgeName") || Eq(name, L"name"))
            return Set(out, 0x0068, tString);

        if (Eq(name, L"m_sMasterName") || Eq(name, L"master_name"))
            return Set(out, 0x009C, tString);

        if (Eq(name, L"m_nSkillLevel") || Eq(name, L"skill_level"))
            return Set(out, 0x00E4, tInt);

        if (Eq(name, L"m_nStatus") || Eq(name, L"status"))
            return Set(out, 0x00F8, tInt);

        if (Eq(name, L"m_bIsGuilty") || Eq(name, L"is_guilty"))
            return Set(out, 0x00FC, tInt);

        if (Eq(name, L"m_nOnlineMemberCount") || Eq(name, L"member_count"))
            return Set(out, 0x0118, tInt);

        if (Eq(name, L"m_nCastleDbId") || Eq(name, L"castle_id"))
            return Set(out, 0x0104, tInt);

        if (Eq(name, L"m_nAgitDbId") || Eq(name, L"agit_id"))
            return Set(out, 0x0108, tInt);

        // Campos extendidos GX en CPledgeSharedData.
        if (Eq(name, L"m_nReputation") || Eq(name, L"nReputation") || Eq(name, L"Reputation") || Eq(name, L"reputation"))
            return Set(out, 0x0624, tInt);

        if (Eq(name, L"m_nFortressId") || Eq(name, L"m_nFortressDbId") || Eq(name, L"nFortressID") || Eq(name, L"FortressID") || Eq(name, L"fortress_id"))
            return Set(out, 0x0688, tInt);

        if (Eq(name, L"wsSubMaster100") || Eq(name, L"SubMaster100") || Eq(name, L"sub_master_100"))
            return Set(out, 0x068C, tString);

        if (Eq(name, L"wsSubMaster200") || Eq(name, L"SubMaster200") || Eq(name, L"sub_master_200"))
            return Set(out, 0x06BE, tString);

        if (Eq(name, L"wsSubMaster1001") || Eq(name, L"SubMaster1001") || Eq(name, L"sub_master_1001"))
            return Set(out, 0x06F0, tString);

        if (Eq(name, L"wsSubMaster1002") || Eq(name, L"SubMaster1002") || Eq(name, L"sub_master_1002"))
            return Set(out, 0x0722, tString);

        if (Eq(name, L"wsSubMaster2001") || Eq(name, L"SubMaster2001") || Eq(name, L"sub_master_2001"))
            return Set(out, 0x0754, tString);

        if (Eq(name, L"wsSubMaster2002") || Eq(name, L"SubMaster2002") || Eq(name, L"sub_master_2002"))
            return Set(out, 0x0786, tString);

        if (Eq(name, L"nHasAcademy") || Eq(name, L"HasAcademy") || Eq(name, L"has_academy"))
            return Set(out, 0x07B8, tInt);

        if (Eq(name, L"nHasSubUnit100") || Eq(name, L"HasSubUnit100") || Eq(name, L"has_sub_unit_100"))
            return Set(out, 0x07BC, tInt);

        if (Eq(name, L"nHasSubUnit200") || Eq(name, L"HasSubUnit200") || Eq(name, L"has_sub_unit_200"))
            return Set(out, 0x07C0, tInt);

        if (Eq(name, L"nHasSubUnit1001") || Eq(name, L"HasSubUnit1001") || Eq(name, L"has_sub_unit_1001"))
            return Set(out, 0x07C4, tInt);

        if (Eq(name, L"nHasSubUnit1002") || Eq(name, L"HasSubUnit1002") || Eq(name, L"has_sub_unit_1002"))
            return Set(out, 0x07C8, tInt);

        if (Eq(name, L"nHasSubUnit2001") || Eq(name, L"HasSubUnit2001") || Eq(name, L"has_sub_unit_2001"))
            return Set(out, 0x07CC, tInt);

        if (Eq(name, L"nHasSubUnit2002") || Eq(name, L"HasSubUnit2002") || Eq(name, L"has_sub_unit_2002"))
            return Set(out, 0x07D0, tInt);

        if (Eq(name, L"nDelegateCLID") || Eq(name, L"DelegateCLID") || Eq(name, L"delegate_clid"))
            return Set(out, 0x07D4, tInt);

        if (Eq(name, L"nTotalCount") || Eq(name, L"TotalCount") || Eq(name, L"total_count"))
            return Set(out, 0x07D8, tInt);

        // OJO: PowerData[] es INT64. NASC C4 no tiene un fetch_i8 claro en este resolver.
        // Si necesitás usarlo en scripts, exponelo como dos int32 por slot o agregá un opcode/fetch específico.

        FallbackMemberFn Fallback = reinterpret_cast<FallbackMemberFn>(FALLBACK_MEMBER_ADDR);
        return Fallback(self, out, name);
    }

    void Install()
    {
        WriteInstructionJmp(static_cast<UINT32>(RESOLVE_PLEDGE_MEMBER_ADDR), reinterpret_cast<UINT32>(ResolvePledgeMember));
    }
}


namespace CompilerC4CreatureResolverFix
{
    // Este NO reemplaza todo sub_430D50.
    // Solo reemplaza el call final de sub_430D50 -> sub_431E20, cuando CSharedCreatureData
    // no encontró el campo. Así no hay que reimplementar todos los campos de talker.
    static const UINT64 CREATURE_FALLBACK_CALL_ADDR = 0x0000000000431928ULL; // call sub_431E20 dentro de sub_430D50
    static const UINT64 BASE_MEMBER_ADDR            = 0x0000000000431E20ULL; // sub_431E20 original

    struct MemberResolveResult
    {
        UINT64 offset;
        UINT64 type;
    };

    typedef MemberResolveResult* (__fastcall *BaseMemberFn)(void* self, MemberResolveResult* out, const wchar_t* name);

    static UINT64 ReadQword(UINT64 address)
    {
        __try { return *reinterpret_cast<UINT64*>(address); }
        __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }

    static bool Eq(const wchar_t* a, const wchar_t* b)
    {
        return (a && b && wcscmp(a, b) == 0);
    }

    static MemberResolveResult* Set(MemberResolveResult* out, UINT32 offset, UINT64 type)
    {
        if (out)
        {
            out->offset = static_cast<UINT64>(offset);
            out->type = type;
        }
        return out;
    }

    MemberResolveResult* __fastcall ResolveCreatureFallbackMember(void* self, MemberResolveResult* out, const wchar_t* name)
    {
        if (name)
        {
            CompilerC4BaseFix::EnsureTypeSystem();
            const UINT64 tInt = ReadQword(CompilerC4BaseFix::TYPE_INT_QWORD_ADDR);

            // CSharedCreatureData:
            //   pledge_id         = 0x0318 / 792
            //   pledge_type       = 0x0838 / 2104
            //   is_pledge_master  = 0x0320 / 800
            // En NASC original falta pledgeType/pledge_type, por eso tira:
            //   field[pledgeType] doesn't exist
            if (Eq(name, L"m_nPledgeType") || Eq(name, L"pledge_type") || Eq(name, L"pledgeType") || Eq(name, L"PledgeType"))
                return Set(out, 0x0838, tInt);

            if (Eq(name, L"builder_level"))
                return Set(out, 0x0618, tInt);


        }

        BaseMemberFn Base = reinterpret_cast<BaseMemberFn>(BASE_MEMBER_ADDR);
        return Base(self, out, name);
    }

    void Install()
    {
        WriteInstructionCall(static_cast<UINT32>(CREATURE_FALLBACK_CALL_ADDR), reinterpret_cast<UINT32>(ResolveCreatureFallbackMember));
    }
}



std::wstring Compiler::exeFilename;
std::string Compiler::filename;
bool Compiler::close = false;
bool Compiler::closeOnError = false;

void Compiler::Init()
{
	int argc;
	wchar_t **argv;
	argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (!argv) {
		MessageBox(0, L"Couldn't parse command line arguments (CommandLineToArgvW failed)", L"Error", 0);
		exit(0);
	}
	std::vector<std::wstring> args;
	for (size_t i = 0; i < argc; ++i) {
		args.push_back(std::wstring(argv[i]));
	}
	LocalFree(argv);

	exeFilename = args[0];
	if (args.size() > 1) {
		for (size_t i = 1; i < args.size(); ++i) {
			if (args[i] == L"-c" || args[i] == L"--close") {
				close = true;
			} else if (args[i] == L"-e" || args[i] == L"--close-on-error") {
				closeOnError = true;
			} else if (filename.empty()) {
				filename = Narrow(args[i]);
			} else {
				wchar_t buffer[4096];
				if (args[0].size() < 2048) {
					wsprintf(buffer, L"Usage:\r\n%s [-c|--close] [-e|--close-on-error] [FILENAME]", exeFilename.c_str());
				} else {
					wsprintf(buffer, L"Usage:\r\n%s... [-c|--close] [-e|--close-on-error] [FILENAME]", exeFilename.substr(0, 2048).c_str());
				}
				MessageBox(0, buffer, L"Invalid arguments", 0);
				exit(0);
			}
		}
	}
	if (filename.empty()) {
		return;
	}

	//CompilerC4Fixes::Init();

	WriteInstructionCall(0x4013C0 + 0x29A, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4013C0 + 0x347, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4013C0 + 0x56D, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x22A, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x350, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0xB31, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x1518, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x15C6, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x1677, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x17CF, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x19F6, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x1BB9, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x1D4A, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x1F90, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2161, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x21D3, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2521, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2564, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2636, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2733, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x28AA, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2A63, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2BA8, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x2DFE, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x3152, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x3421, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x35E1, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x37A1, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x3B7C, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x3E32, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x428F, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x4471, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x4533, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x48A6, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x48F2, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x49C8, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x4B4C, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x4FDE, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5091, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5123, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x55D9, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5649, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x57F5, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x585D, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5A2A, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5AD3, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5B71, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5CD9, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5F1E, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x5F86, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x4067F0 + 0x61CB, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x40D570 + 0x1C, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x6001F0 + 0x89, reinterpret_cast<UINT32>(LogErrora));
	WriteInstructionCall(0x6001F0 + 0xC2, reinterpret_cast<UINT32>(LogErrora));

	WriteInstructionCall(0x40D58C, reinterpret_cast<UINT32>(LogErrora));

	CompilerC4PledgeResolverFix::Install();
	CompilerC4CreatureResolverFix::Install();




	WriteInstructionCall(0x581BDE, reinterpret_cast<UINT32>(Compile));			//54817C
	WriteInstructionJmp(0x613A30, reinterpret_cast<UINT32>(exit));				//42B140
	WriteInstructionJmp(0x4965C3, 0x4965E3);		//475826    475846
	WriteAddress(0x40D434 + 3, 0x68BE08);		//5BE2EC   665030
	WriteMemoryBYTES(0x46ACD0, "\x48\x31\xC0\xC3", 4);	//448108
	WriteMemoryBYTES(0x46AFD0, "\x48\x31\xC0\xC3", 4);	//44838C
	WriteMemoryBYTES(0x4B9E20, "\x48\x31\xC0\xC3", 4);	//482A60    NO ESTOY SEGURO
	WriteMemoryBYTES(0x525E40, "\x48\x31\xC0\xC3", 4);	//55C82C	NO ESTOY SEGURO
	WriteMemoryBYTES(0x5245C0, "\x48\x31\xC0\xC3", 4);	//596998	NO ESTOY SEGURO
	WriteMemoryBYTES(0x524810, "\x48\x31\xC0\xC3", 4);	//596A28
	WriteMemoryBYTES(0x524A60, "\x48\x31\xC0\xC3", 4);	//596AB8
	WriteNOP(0x40D43B, 5);		//5BE2F3
	WriteNOP(0x60C9D3, 5);		//5B9EF7
	WriteNOP(0x60CA0F, 5);		//5B9F39
	WriteNOP(0x496B04, 5);		//474D73
	WriteNOP(0x448923, 5);		//41C7AA
	WriteInstructionCall(0x4059EF, 0x618180);	//5E9210
	WriteNOP(0x581BA1, 30);	//PARA PODER USARLO SIN LEVANTAR CACHED

	//WriteMemoryBYTES(0x6793A0, "00\x00\x02\x00\x06\x00\x00\x00\x03\x00\x03\x00\x0B\x00\x04\x00\x03\x00\x05\x00\x05\x00\x03\x00\x05\x00\x06\x00\x07\x00\x02\x00\x07\x00\x07\x00\x00\x00\x08\x00\x08\x00\x03\x00\x09\x00\x08\x00\x03\x00\x0A\x00\x08\x00\x01\x00\x0B\x00\x08\x00\x00\x00\x0C\x00\x0A\x00\x00\x00\x0D\x00\x09\x00\x03\x00\x0E\x00\x09\x00\x00\x00\xFF\xFF\x0B\x00\x02\x00\xFF\xFF\x0B\x00\x00\x00\xFF\xFF\x0C\x00\x05\x00\x0F\x00\x0C\x00\x05\x00\x10\x00\x0C\x00\x05\x00\x11\x00\x0C\x00\x05\x00\x12\x00\x0C\x00\x03\x00\x13\x00\x0C\x00\x03\x00\x14\x00\x0E\x00\x00\x00\x15\x00\x0D\x00\x03\x00\x16\x00\x0D\x00\x00\x00\xFF\xFF\x0F\x00\x02\x00\xFF\xFF\x0F\x00\x00\x00\xFF\xFF\x10\x00\x05\x00\x17\x00\x10\x00\x05\x00\x18\x00\x10\x00\x05\x00\x19\x00\x10\x00\x05\x00\x1A\x00\x11\x00\x00\x00\x1B\x00\x10\x00\x08\x00\x1C\x00\x12\x00\x00\x00\x1D\x00\x10\x00\x08\x00\x1E\x00\x13\x00\x03\x00\xFF\xFF\x13\x00\x01\x00\xFF\xFF\x14\x00\x0D\x00\x1F\x00\x14\x00\x0D\x00\x20\x00\x14\x00\x0B\x00\x21\x00\x14\x00\x0B\x00\x22\x00\x14\x00\x0F\x00\x23\x00\x14\x00\x0F\x00\x24\x00\x15\x00\x03\x00\x25\x00\x15\x00\x01\x00\x26\x00\x16\x00\x03\x00\xFF\xFF\x16\x00\x03\x00\xFF\xFF\x16\x00\x01\x00\xFF\xFF\x16\x00\x01\x00\xFF\xFF\x16\x00\x00\x00\xFF\xFF\x17\x00\x05\x00\x27\x00\x17\x00\x09\x00\x28\x00\x18\x00\x01\x00\x29\x00\x19\x00\x02\x00\xFF\xFF\x19\x00\x00\x00\xFF\xFF\x1A\x00\x02\x00\x2A\x00\x1A\x00\x00\x00\xFF\xFF\x1C\x00\x00\x00\x2B\x00\x1D\x00\x00\x00\x2C\x00\x1B\x00\x08\x00\x2D\x00\x1E\x00\x00\x00\x2E\x00\x1B\x00\x04\x00\xFF\xFF\x1F\x00\x03\x00\x2F\x00\x20\x00\x02\x00\x30\x00\x20\x00\x00\x00\x31\x00\x21\x00\x02\x00\x32\x00\x22\x00\x00\x00\x33\x00\x21\x00\x02\x00\x34\x00\x21\x00\x02\x00\x35\x00\x21\x00\x02\x00\x36\x00\x21\x00\x01\x00\x37\x00\x21\x00\x06\x00\x38\x00\x23\x00\x00\x00\x39\x00\x21\x00\x09\x00\x3A\x00\x24\x00\x00\x00\x3B\x00\x25\x00\x00\x00\x3C\x00\x21\x00\x07\x00\x3D\x00\x26\x00\x00\x00\x3E\x00\x21\x00\x08\x00\x3F\x00\x27\x00\x00\x00\x40\x00\x28\x00\x00\x00\x41\x00\x29\x00\x00\x00\x42\x00\x21\x00\x0C\x00\x43\x00\x21\x00\x02\x00\x44\x00\x21\x00\x02\x00\x45\x00\x2A\x00\x00\x00\x46\x00\x2B\x00\x02\x00\xFF\xFF\x2B\x00\x00\x00\xFF\xFF\x2D\x00\x00\x00\x47\x00\x2C\x00\x05\x00\x48\x00\x2C\x00\x04\x00\x49\x00\x2C\x00\x04\x00\x4A\x00\x2E\x00\x01\x00\x4B\x00\x2E\x00\x00\x00\x4C\x00\x30\x00\x00\x00\x4D\x00\x2F\x00\x04\x00\x4E\x00\x2F\x00\x01\x00\x4F\x00\x31\x00\x01\x00\x50\x00\x33\x00\x00\x00\x51\x00\x32\x00\x04\x00\x52\x00\x32\x00\x01\x00\x53\x00\x34\x00\x01\x00\x54\x00\x36\x00\x00\x00\x55\x00\x35\x00\x04\x00\x56\x00\x35\x00\x01\x00\x57\x00\x38\x00\x00\x00\x58\x00\x37\x00\x04\x00\x59\x00\x39\x00\x00\x00\x5A\x00\x37\x00\x04\x00\x5B\x00\x3A\x00\x00\x00\x5C\x00\x37\x00\x04\x00\x5D\x00\x3B\x00\x00\x00\x5E\x00\x37\x00\x04\x00\x5F\x00\x3C\x00\x00\x00\x60\x00\x37\x00\x04\x00\x61\x00\x3D\x00\x00\x00\x62\x00\x37\x00\x04\x00\x63\x00\x3E\x00\x00\x00\x64\x00\x37\x00\x04\x00\x65\x00\x3F\x00\x00\x00\x66\x00\x37\x00\x04\x00\x67\x00\x40\x00\x00\x00\x68\x00\x37\x00\x04\x00\x69\x00\x41\x00\x00\x00\x6A\x00\x37\x00\x04\x00\x6B\x00\x37\x00\x01\x00\x6C\x00\x42\x00\x03\x00\x6D\x00\x42\x00\x01\x00\x6E\x00\x42\x00\x01\x00\x6F\x00\x42\x00\x01\x00\x70\x00\x42\x00\x02\x00\x71\x00\x42\x00\x02\x00\x72\x00\x42\x00\x01\x00\x73\x00\x42\x00\x03\x00\x74\x00\x43\x00\x00\x00\x75\x00\x42\x00\x05\x00\x76\x00\x42\x00\x03\x00\x77\x00\x42\x00\x05\x00\x78\x00\x44\x00\x00\x00\x79\x00\x42\x00\x07\x00\x7A\x00\x42\x00\x02\x00\x7B\x00\x42\x00\x02\x00\x7C\x00\x45\x00\x01\x00\x7D\x00\x45\x00\x03\x00\x7E\x00\x46\x00", 864);	//596AB8

}

int Compiler::LogErrora(void*, const wchar_t* format, ...)
{
	va_list va;
    va_start(va, format);
	g_Log.AddV(LogError, format, va);
	vwprintf(format, va);
    va_end(va);
	return 1;
}


void Compiler::Compile()
{
	//CompilerC4Fixes::BeforeCompile();


	std::string outputFilename = filename + ".obj";

	size_t pos = filename.rfind(".");
	if (pos != std::string::npos) {
		outputFilename = filename.substr(0, pos) + ".obj";
	}

	std::wstring wfilename = Widen(filename);
	std::wstring woutputFilename = Widen(outputFilename);

	g_Log.Add(LogError, L" ");
	g_Log.Add(LogError, L"Going to compile %s to %s", wfilename.c_str(), woutputFilename.c_str());
	g_Log.Add(LogError, L" ");

	if (!std::wifstream(filename.c_str())) {
		g_Log.Add(LogError, L"Can't open input file %s", wfilename.c_str());
		Done(false);
	}

	*reinterpret_cast<int*>(0x2EBD7E8) = 1; // enable logging		37886B8

	Parser parser;
	reinterpret_cast<void*(*)(void*)>(0x405CD0)(&parser); // construct parser	5C9980		

	CompilerC4BaseFix::EnsureTypeSystem();


	reinterpret_cast<void(*)(UINT64, UINT64, FILE*)>(0x5B2AC0)(0x9BFC2A0, 0x4407AC, 0); // load pch db	55A890   36E58D0   649CA8

	// this is how we can add @variables
	// reinterpret_cast<void(*)(UINT64, const wchar_t*, int)>(0x55B18C)(0x36E58D0, L"variable", 123);

	InputFile inputFile;
	reinterpret_cast<void(*)(InputFile*, const char*, int, int)>(0x41CA90)(&inputFile, filename.c_str(), 1, 1); // open input file  4086F8

	if (inputFile.something2[inputFile.something1] & 6) { // check input file OK
		g_Log.Add(LogError, L"Can't open input file!");
		Done(false);
	}
	g_Log.Add(LogError, L"Creating parser...");

	if (!reinterpret_cast<bool(*)(Parser*, const wchar_t*)>(0x40D3C0)(&parser, wfilename.c_str())) { // give file to parser   5BE2B4
		g_Log.Add(LogError, L"Failed to create parser");
		Done(false);
	}

	g_Log.Add(LogError, L"Registering constants...");

//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_IDLE", 0);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_MOVE_AROUND", 1);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_DO_NOTHING", 2);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_ATTACK", 3);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_CHASE", 4);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_FLEE", 5);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_GET_ITEM", 6);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_FOLLOW", 7);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_DECAYING", 8);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_MOVE_TO_WAY_POINT", 9);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_USE_SKILL", 10);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_MOVE_TO", 11);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_EFFECT_ACTION", 12);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_EFFECT_ACTION2", 13);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_PET_DEFAULT", 14);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_MOVE_TO_TARGET", 15);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_MOVE_SUPERPOINT", 16);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PSTATE_MOVE_FREEWAY", 17);

//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"MSTATE_NORMAL", 0);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"MSTATE_BERSERK", 1);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"MS_SILENCE", 2);

//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"FRIEND", 0);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"SAME_PARTY", 1);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"SAME_BLOODPLEDGE", 2);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"PC", 3);
//	reinterpret_cast<void(*)(unsigned char*, const wchar_t*, int)>(0x4612A0)(&parser.padding[0x178], L"NPC", 4);


	g_Log.Add(LogError, L"Creating output file...");

	reinterpret_cast<void(*)(const char*)>(0x446370)(outputFilename.c_str()); // open output	419D84


//wchar_t buffer[4096];
//wsprintf(buffer, L"offset[%d]", &parser);
//MessageBox(0, buffer, L"offset", 0);


	reinterpret_cast<void(*)(int, int, int, int, int, int)>(0x446530)( // write header	//419E40
		sizeof(void*), 427, 408, 235, 125, 0);

	*reinterpret_cast<UINT32*>(reinterpret_cast<char*>(&parser) + 0x110) = 4; // mode?	///A??????????



//wsprintf(buffer, L"offset[%d]", &parser);
//MessageBox(0, buffer, L"offset", 0);


	g_Log.Add(LogError, L"Compiling...");

	bool error = reinterpret_cast<UINT32(*)(Parser*)>(0x612630)(&parser); // compile		5D7F70		//sub_405CD0 *v1


	int errors = *reinterpret_cast<UINT32*>(0x2EBD7F0); // get error count	37886C0

	reinterpret_cast<void(*)()>(0x446710)(); // close output file		//419F00

	if (error || errors) {
		g_Log.Add(LogError, L"Compilation failed, error count = %d", errors);
		Done(false);
	} else {
		g_Log.Add(LogError, L"Compilation done");
	}

	Done(true);
}

void Compiler::Done(bool status)
{
	if (close && status) {
		exit(0);
	}
	if (closeOnError && !status) {
		exit(1);
	}
	for (;;) {
		Sleep(100);
	}
}

