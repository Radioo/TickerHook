// dllmain.cpp : Defines the entry point for the DLL application.
#include "pch.h"
#include "WSServer.cpp"

#if _WIN64
#pragma comment(lib, "libMinHook.x64.lib")
#else
#pragma comment(lib, "libMinHook.x86.lib")
#endif

// Globals
std::map<std::string, std::string> params;
bool serverMode;
broadcast_server s;
uintptr_t bm2dx_addr = 0;
std::string FilePath;
void(*TickerOut)(const char*) = nullptr;

// Writes to specified file when file mode in on
void writeToFile(const char* text)
{
    std::ofstream tickerTextFile;
    tickerTextFile.open(FilePath);
    tickerTextFile << text;
    tickerTextFile.close();
}

// Sends text to the server when server mode is on
void sendViaServer(const char* text)
{
    s.send(text);
}

// Hooked functions
__int64(__fastcall* Ticker28_1)(char* a1, int a2) = nullptr;
__int64 __fastcall Ticker28_1_rep(char* a1, int a2)
{
    //std::cout << "Fired1! " << a1 << std::endl;
    TickerOut(a1);

    return Ticker28_1(a1, a2);
}

__int64(__fastcall* Ticker28_2)(char* a1, int a2) = nullptr;
__int64 __fastcall Ticker28_2_rep(char* a1, int a2)
{
    //std::cout << "Fired2! " << a1 << std::endl;
    TickerOut(a1);

    return Ticker28_2(a1, a2);
}

__int64(__fastcall* Ticker28_3)(__int64 a1, int a2, char a3) = nullptr;
__int64 __fastcall Ticker28_3_rep(__int64 a1, int emptystringflag, char a3)
{
    if (!emptystringflag)
    {
        //std::cout << "Fired3! a1: " << (char*)a1 << std::endl;
        TickerOut((char*)a1);
    }

    return Ticker28_3(a1, emptystringflag, a3);
}

__int64(__fastcall* Stage)(void* a1, void* a2) = nullptr;
__int64 __fastcall Stage_rep(void* a1, void* a2)
{
    std::cout << "STAGE SCENE" << std::endl;

    return Stage(a1, a2);
}

DWORD* (__fastcall* MusicInfoFunc)(__int64 a1, DWORD* a2, __int64 MusicInfo, unsigned int a4, int a5, unsigned int a6) = nullptr;
DWORD* __fastcall MusicInfoFunc_rep(__int64 a1, DWORD* a2, __int64 MusicInfo, unsigned int a4, int a5, unsigned int a6)
{
    std::cout << "MInfo: " << MusicInfo << std::endl;

    return MusicInfoFunc(a1, a2, MusicInfo, a4, a5, a6);
}

// Separate thread for the server
DWORD WINAPI StartServer(LPVOID dll_instance)
{
    std::cout << "Server started!" << std::endl;
    s.run(10573);

    return EXIT_SUCCESS;
}

// DllMain
BOOL APIENTRY DllMain(HMODULE dll_instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH)
    {
        AllocConsole();
        freopen_s((FILE**)stdout, "CONOUT$", "w", stdout);
        DisableThreadLibraryCalls(dll_instance);

        MH_Initialize();

        bm2dx_addr = uintptr_t(GetModuleHandleA("bm2dx.dll"));

        // Parse config file
        std::ifstream cFile("TickerHook.ini");
        if (cFile.is_open())
        {
            std::string line;
            while (getline(cFile, line)) {
                line.erase(std::remove_if(line.begin(), line.end(), isspace),
                    line.end());
                if (line[0] == '#' || line.empty())
                    continue;
                auto delimiterPos = line.find("=");
                auto name = line.substr(0, delimiterPos);
                auto value = line.substr(delimiterPos + 1);
                std::cout << name << "=" << value << '\n';
                params.insert(std::pair<std::string, std::string>(name, value));
            }
            // set globals from config
            if (params["mode"] == "server")
            {
                serverMode = true;
                std::cout << "Server mode" << std::endl;
                CreateThread(NULL, NULL, StartServer, dll_instance, NULL, NULL);
                TickerOut = &sendViaServer;
            }
            else
            {
                std::cout << "File mode" << std::endl;
                FilePath = params["filepath"];
                TickerOut = &writeToFile;
            }

        }
        else {
            std::cerr << "Couldn't open config file for reading.\n";
            exit(1);
        }

        uintptr_t TickerMusicSelectAddr1 = 0x783DF0;
        uintptr_t TickerMusicSelectAddr2 = 0x783E80;
        uintptr_t TickerMusicSelectAddr3 = 0x784210;
        uintptr_t StageAddr = 0x746300;
        uintptr_t MusicInfoFuncAddr = 0x23FD80;

        MH_CreateHook(
            reinterpret_cast<void*>(bm2dx_addr + TickerMusicSelectAddr1),
            reinterpret_cast<void*>(Ticker28_1_rep),
            reinterpret_cast<void**>(&Ticker28_1)
        );
        MH_CreateHook(
            reinterpret_cast<void*>(bm2dx_addr + TickerMusicSelectAddr2),
            reinterpret_cast<void*>(Ticker28_2_rep),
            reinterpret_cast<void**>(&Ticker28_2)
        );
        MH_CreateHook(
            reinterpret_cast<void*>(bm2dx_addr + TickerMusicSelectAddr3),
            reinterpret_cast<void*>(Ticker28_3_rep),
            reinterpret_cast<void**>(&Ticker28_3)
        );
        MH_CreateHook(
            reinterpret_cast<void*>(bm2dx_addr + StageAddr),
            reinterpret_cast<void*>(Stage_rep),
            reinterpret_cast<void**>(&Stage)
        );
        MH_CreateHook(
            reinterpret_cast<void*>(bm2dx_addr + MusicInfoFuncAddr),
            reinterpret_cast<void*>(MusicInfoFunc_rep),
            reinterpret_cast<void**>(&MusicInfoFunc)
        );

        MH_EnableHook(MH_ALL_HOOKS);

        std::cout << "TickerHook for IIDX28 (2021091500)" << std::endl;
        std::cout << "Base module address is: ";
        std::cout << std::hex << bm2dx_addr << std::endl;

        if (reason == DLL_PROCESS_DETACH)
            MH_Uninitialize();
    }
    return TRUE;
}