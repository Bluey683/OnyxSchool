#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#ifdef _WIN32
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#endif
#if ONYX_HAS_TTF
#include <SDL2/SDL_ttf.h>
#endif
#if ONYX_HAS_VULKAN
#include <vulkan/vulkan.h>
#endif
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <cmath>
#include <fstream>
#include <sstream>
#include <cstring>
#include <cctype>
#include <chrono>
#include <map>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <psapi.h>
#include <process.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#endif
#if ONYX_HAS_PNG
#include <png.h>
#endif
#if ONYX_HAS_ASSIMP
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#endif

struct Settings {
    int maxFPS = 60; // 0 = unlimited
    bool showFPS = true;
    bool vsync = true;
    bool fullscreen = false;
    bool showPerformanceOverlay = true;
    float sensitivity = 0.12f;
    int quality = 1; // 0 Low, 1 Medium, 2 High, 3 Ultra
    int graphicsAPI = 0; // 0 OpenGL, 1 Vulkan (verification/selection only)
    int language = 1; // 0 English, 1 Portuguese-BR, 2 Spanish, 3 French, 4 German, 5 Italian, 6 Japanese, 7 Korean, 8 Chinese, 9 Russian
};

enum class Screen { Loading, MainMenu, Tutorial, Playing, DayEnd, Settings, Graphics, GPUInfo, Debug };
static SDL_Window* window = nullptr;
static SDL_GLContext glContext = nullptr;
static SDL_GameController* activeController = nullptr;
static Settings settings;
static Screen screen = Screen::Loading;
static Screen debugReturnScreen = Screen::MainMenu;
static bool debugEnabled = false; // F4 toggles collision visualization while playing
static bool tutorialCompleted = false;
static int tutorialStep = 0;
static bool mainDoorOpen = false;
static float dayElapsedSeconds = 0.0f; // 1 real second = 1 in-game minute
static int dayNumber = 1;
static int roomsVisited = 0;
static bool visitedRooms[20]{};
static bool dayEndShown = false;
static Uint64 loadingStarted = 0;
static int dialogueIndex = 0;
static bool running = true;
static bool keys[SDL_NUM_SCANCODES]{};
static int width = 1280, height = 720;
static float playerX = 0.0f, playerZ = 5.0f, yaw = 0.0f, pitch = 0.0f;
static float jumpHeight = 0.0f, jumpVelocity = 0.0f;
static bool onGround = true;
static float playerRadius = 0.28f;
static float fps = 0.0f;
static unsigned int fpsFrames = 0;
static Uint64 fpsLastTime = 0;
static std::string gpuReport = "GPU verification has not run yet. Press G in the main menu.";
static std::string gpuUpgradeAdvice = "Run GPU verification to check graphics compatibility.";
static std::string status = "ONYX SCHOOL";
struct RemotePlayer { std::string name; float x=0.f, z=0.f; };
#ifdef _WIN32
using OnyxNetSocket = SOCKET;
using OnyxSocketLength = int;
static constexpr OnyxNetSocket ONYX_INVALID_SOCKET = INVALID_SOCKET;
static bool winsockStarted = false;
static bool startNetworkRuntime() {
    if (winsockStarted) return true;
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        status = "Multiplayer: WSAStartup failed";
        return false;
    }
    winsockStarted = true;
    return true;
}
static void stopNetworkRuntime() { if (winsockStarted) { WSACleanup(); winsockStarted = false; } }
static void closeSocketHandle(OnyxNetSocket s) { if (s != ONYX_INVALID_SOCKET) closesocket(s); }
static int onyxProcessId() { return _getpid(); }
#else
using OnyxNetSocket = int;
using OnyxSocketLength = socklen_t;
static constexpr OnyxNetSocket ONYX_INVALID_SOCKET = -1;
static bool startNetworkRuntime() { return true; }
static void stopNetworkRuntime() {}
static void closeSocketHandle(OnyxNetSocket s) { if (s >= 0) ::close(s); }
static int onyxProcessId() { return static_cast<int>(getpid()); }
#endif
static OnyxNetSocket netSocket = ONYX_INVALID_SOCKET;
static bool netSocketValid() { return netSocket != ONYX_INVALID_SOCKET; }
static bool multiplayerConnected = false;
static sockaddr_in serverAddress{};
static std::string serverHost = "127.0.0.1";
static int serverPort = 27888;
static std::vector<RemotePlayer> remotePlayers;
static Uint64 lastNetworkSend = 0;
static std::string playerName = "Student";
static bool chatInputActive = false;
static std::string chatInput;
static std::vector<std::string> chatHistory;
static float gameBallX=26.0f, gameBallZ=25.0f, gameBallVX=0.0f, gameBallVZ=0.0f;
static Uint64 gameBallTick=0;
#if ONYX_HAS_TTF
static TTF_Font* overlayFont = nullptr;
#endif
static bool ptBR();
static bool openGameController(int deviceIndex) {
    if(activeController || !SDL_IsGameController(deviceIndex)) return false;
    activeController=SDL_GameControllerOpen(deviceIndex);
    if(activeController) { status=std::string("Controller connected: ")+SDL_GameControllerName(activeController); return true; }
    return false;
}
static void closeGameControllerIfInstance(SDL_JoystickID instance) {
    if(!activeController) return;
    SDL_Joystick* joystick=SDL_GameControllerGetJoystick(activeController);
    if(joystick && SDL_JoystickInstanceID(joystick)==instance) {
        SDL_GameControllerClose(activeController); activeController=nullptr; status="Controller disconnected";
    }
}
struct CollisionBox { float minX, minZ, maxX, maxZ, maxY; const char* name; };
struct RoomTarget { const char* en; const char* pt; float x, z; };
// These are visit points in the current prototype layout, not 20 separate mesh files.
static const RoomTarget roomTargets[20] = {
    {"Classroom A", "Sala de aula A", -13.3f, -27.0f},
    {"Classroom B", "Sala de aula B", -13.3f, -20.5f},
    {"Classroom C", "Sala de aula C", -13.3f, -14.0f},
    {"Teacher area", "Area dos professores", 12.7f, -27.0f},
    {"Classroom D", "Sala de aula D", 12.7f, -20.5f},
    {"Classroom E", "Sala de aula E", 12.7f, -14.0f},
    {"Library aisle 1", "Biblioteca corredor 1", -25.3f, -20.5f},
    {"Library aisle 2", "Biblioteca corredor 2", -25.3f, -14.0f},
    {"Library aisle 3", "Biblioteca corredor 3", -25.3f, -7.5f},
    {"Library reading area", "Area de leitura", -25.3f, 5.0f},
    {"Science lab 1", "Laboratorio 1", 25.0f, -20.0f},
    {"Science lab 2", "Laboratorio 2", 25.0f, -12.0f},
    {"Science lab 3", "Laboratorio 3", 25.0f, -4.0f},
    {"Science cabinet", "Armario do laboratorio", 24.5f, 8.0f},
    {"Cafeteria table A", "Mesa do refeitorio A", -28.5f, 22.0f},
    {"Cafeteria table B", "Mesa do refeitorio B", -28.5f, 28.0f},
    {"Cafeteria table C", "Mesa do refeitorio C", -28.5f, 34.0f},
    {"Gym court A", "Quadra A", 26.0f, 22.0f},
    {"Gym court B", "Quadra B", 26.0f, 29.0f},
    {"Gym court C", "Quadra C", 26.0f, 36.0f}
};
static const std::vector<CollisionBox>& collisionBoxes() {
    static const std::vector<CollisionBox> boxes = [] {
        std::vector<CollisionBox> b;
        auto add=[&](float x,float z,float hx,float hz,const char* name){
            std::string n=name; float h=1.0f;
            if(n.find("wall")!=std::string::npos || n.find("Wall")!=std::string::npos) h=4.6f;
            else if(n.find("shelf")!=std::string::npos) h=3.0f;
            else if(n.find("cabinet")!=std::string::npos) h=2.8f;
            else if(n.find("hoop")!=std::string::npos) h=3.8f;
            else if(n.find("Tree")!=std::string::npos || n.find("tree")!=std::string::npos) h=2.4f;
            else if(n.find("chair")!=std::string::npos) h=.9f;
            else if(n.find("bench")!=std::string::npos) h=.85f;
            else if(n.find("desk")!=std::string::npos || n.find("table")!=std::string::npos) h=1.05f;
            else if(n.find("Lab")!=std::string::npos) h=1.4f;
            b.push_back({x-hx,z-hz,x+hx,z+hz,h,name});
        };
        // Main wing shell: openings remain on the south entrance and between wings.
        add(0,-32.0f,16.0f,.25f,"North wall");
        add(-16.0f,-28.5f,.25f,3.5f,"West wall north");
        add(16.0f,-28.5f,.25f,3.5f,"East wall north");
        add(-16.0f,-8.8f,.25f,.8f,"West wall south");
        add(16.0f,-8.8f,.25f,.8f,"East wall south");
        add(-8.75f,-8.0f,7.25f,.25f,"Front wall left");
        add(8.75f,-8.0f,7.25f,.25f,"Front wall right");
        // West and east wing outer walls; inner openings join the main hallway.
        add(-28.0f,-4.0f,.25f,21.0f,"West outer wall");
        add(28.0f,-4.0f,.25f,21.0f,"East outer wall");
        add(-22.0f,-25.0f,6.0f,.25f,"West back wall");
        add(-22.0f,17.0f,6.0f,.25f,"West front wall");
        add(22.0f,-25.0f,6.0f,.25f,"East back wall");
        add(22.0f,17.0f,6.0f,.25f,"East front wall");
        // Classroom desks and chairs.
        for(int row=0;row<3;row++) for(int col=0;col<5;col++) {
            float x=-11.f+col*5.5f, z=-25.f+row*5.f;
            add(x,z,.98f,.66f,"Classroom desk");
            add(x,z+1.0f,.42f,.42f,"Classroom chair");
        }
        // Library shelving and reading tables.
        for(int i=0;i<5;i++) add(-23.f,-19.f+i*6.5f,.75f,2.45f,"Library shelf");
        for(int i=0;i<3;i++) add(-20.f,-15.f+i*9.f,1.95f,.82f,"Library table");
        // Laboratory benches and storage cabinet.
        for(int i=0;i<4;i++) add(22.f,-18.f+i*8.f,1.95f,1.0f,"Lab bench");
        add(26.f,9.f,.65f,2.6f,"Lab cabinet");
        // Cafeteria walls and door opening on the east wall.
        add(-25.f,20.f,11.f,.25f,"Cafeteria back wall"); add(-25.f,36.f,11.f,.25f,"Cafeteria front wall");
        add(-36.f,23.f,.25f,3.f,"Cafeteria west wall"); add(-36.f,33.f,.25f,3.f,"Cafeteria west wall");
        add(-14.f,23.f,.25f,3.f,"Cafeteria east wall"); add(-14.f,33.f,.25f,3.f,"Cafeteria east wall");
        // Gym walls and wide west-side opening.
        add(26.f,19.f,11.5f,.25f,"Gym back wall"); add(26.f,39.f,11.5f,.25f,"Gym front wall"); add(37.5f,29.f,.25f,10.f,"Gym east wall");
        add(14.5f,22.5f,.25f,3.5f,"Gym west wall"); add(14.5f,35.5f,.25f,3.5f,"Gym west wall");
        // Cafeteria tables and gym supports.
        for(int row=0;row<3;row++) for(int col=0;col<3;col++) add(-32.f+col*7.f,23.f+row*5.f,1.55f,.82f,"Cafeteria table");
        add(18.f,28.f,.22f,.22f,"Basketball hoop support"); add(34.f,28.f,.22f,.22f,"Basketball hoop support");
        for(int i=0;i<4;i++) add(-5.f+i*3.3f,12.f,1.28f,.36f,"Courtyard bench");
        // Avoid walking through the trees around the campus edge.
        for(int i=0;i<12;i++) add(-48.f+(i%6)*19.f,-42.f+(i/6)*82.f,.55f,.55f,"Tree trunk");
        return b;
    }();
    return boxes;
}
static bool overlapsBox(float x,float z,float radius,const CollisionBox& b) {
    return x+radius>b.minX && x-radius<b.maxX && z+radius>b.minZ && z-radius<b.maxZ;
}
static bool isBlockedAt(float x,float z) {
    if(x < -54.f || x > 54.f || z < -54.f || z > 54.f) return true;
    for(const auto& b:collisionBoxes()) if(overlapsBox(x,z,playerRadius,b)) return true;
    if(!mainDoorOpen) {
        CollisionBox door{-1.35f,-8.18f,1.35f,-7.82f,2.85f,"Main door"};
        if(overlapsBox(x,z,playerRadius,door)) return true;
    }
    // Soft collision with moving student NPCs.
    const float tm=(float)SDL_GetTicks64()/1000.f;
    const float bx[3]={-14.f,7.f,-30.f}, bz[3]={-2.f,13.f,25.f};
    for(int i=0;i<3;i++) {
        float sx=bx[i]+std::sin(tm*.45f+i*2.f)*3.f;
        float sz=bz[i]+std::cos(tm*.35f+i)*2.5f;
        if(std::hypot(x-sx,z-sz) < playerRadius+.42f) return true;
    }
    return false;
}
static std::string currentMissionText() {
    if(!mainDoorOpen) return ptBR() ? "Missao: abra a porta principal (E)" : "Mission: open the main door (E)";
    if(roomsVisited < 20) {
        const auto& r=roomTargets[roomsVisited];
        return std::string(ptBR()?"Missao: visite ":"Mission: visit ") + (ptBR()?r.pt:r.en) + " ("+std::to_string(roomsVisited)+"/20)";
    }
    return ptBR() ? "Missao concluida: aguarde as 12:00" : "Mission complete: wait until 12:00";
}
static void resetDay() {
    dayElapsedSeconds=0.f; roomsVisited=0; std::fill(visitedRooms,visitedRooms+20,false);
    dayEndShown=false; mainDoorOpen=false; playerX=0.f; playerZ=5.f; yaw=0.f; pitch=0.f; jumpHeight=0.f; jumpVelocity=0.f; onGround=true;
}
static void beginGame() {
    resetDay(); tutorialStep=0;
    screen=tutorialCompleted ? Screen::Playing : Screen::Tutorial;
    SDL_SetRelativeMouseMode(screen==Screen::Playing?SDL_TRUE:SDL_FALSE);
}
static void updateMissions() {
    if(!mainDoorOpen) return;
    while(roomsVisited<20) {
        const auto& t=roomTargets[roomsVisited];
        if(std::hypot(playerX-t.x,playerZ-t.z)>2.2f) break;
        visitedRooms[roomsVisited]=true; ++roomsVisited;
        status=std::string(ptBR()?"Local visitado: ":"Visited: ")+(ptBR()?t.pt:t.en);
    }
}
static std::string gameClockText() {
    int elapsedMinutes=std::min(360,(int)dayElapsedSeconds);
    int minuteOfDay=6*60+elapsedMinutes;
    char buffer[24]; std::snprintf(buffer,sizeof(buffer),"%02d:%02d",minuteOfDay/60,minuteOfDay%60);
    return buffer;
}
static float processMemoryMB() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
        return static_cast<float>(counters.WorkingSetSize) / (1024.0f * 1024.0f);
    }
    return -1.0f;
#else
    std::ifstream f("/proc/self/statm"); long total=0,resident=0;
    if(f>>total>>resident) { long pageSize=sysconf(_SC_PAGESIZE); return (float)(resident*pageSize)/(1024.f*1024.f); }
    return -1.f;
#endif
}

static void sendChatMessage(const std::string& text) {
    if (!multiplayerConnected || !netSocketValid() || text.empty()) { status = "Connect to a server before chatting"; return; }
    std::string clean = text;
    for (char& c : clean) if (c == '|' || c == '\n' || c == '\r') c = ' ';
    if (clean.size() > 180) clean.resize(180);
    std::string packet = "CHAT|" + clean;
    sendto(netSocket, packet.data(), static_cast<int>(packet.size()), 0, (sockaddr*)&serverAddress, static_cast<int>(sizeof(serverAddress)));
}
static void disconnectMultiplayer() {
    if (netSocketValid()) closeSocketHandle(netSocket);
    netSocket = ONYX_INVALID_SOCKET; multiplayerConnected = false; remotePlayers.clear();
    status = "Multiplayer disconnected";
}
static bool connectMultiplayer(const std::string& host, int port) {
    disconnectMultiplayer();
    if (!startNetworkRuntime()) return false;
    netSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (!netSocketValid()) { status = "Multiplayer: socket creation failed"; return false; }
#ifdef _WIN32
    u_long nonBlocking = 1;
    if (ioctlsocket(netSocket, FIONBIO, &nonBlocking) != 0) {
        closeSocketHandle(netSocket); netSocket = ONYX_INVALID_SOCKET;
        status = "Multiplayer: cannot set non-blocking socket"; return false;
    }
#else
    int flags = fcntl(netSocket, F_GETFL, 0);
    if (flags >= 0) fcntl(netSocket, F_SETFL, flags | O_NONBLOCK);
#endif
    serverAddress = {}; serverAddress.sin_family = AF_INET; serverAddress.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host.c_str(), &serverAddress.sin_addr) != 1) {
        closeSocketHandle(netSocket); netSocket=ONYX_INVALID_SOCKET; status="Use an IPv4 address, e.g. 192.168.1.20"; return false;
    }
    serverHost=host; serverPort=port; multiplayerConnected=true;
    status="Multiplayer connecting to "+host+":"+std::to_string(port);
    return true;
}
static void networkTick() {
    if (!multiplayerConnected || !netSocketValid()) return;
    Uint64 now=SDL_GetTicks64();
    if (now-lastNetworkSend >= 50) {
        char packet[256]; std::snprintf(packet,sizeof(packet),"POS|%s|%.3f|%.3f",playerName.c_str(),playerX,playerZ);
        sendto(netSocket,packet,static_cast<int>(std::strlen(packet)),0,(sockaddr*)&serverAddress,static_cast<int>(sizeof(serverAddress))); lastNetworkSend=now;
    }
    char buffer[4096];
    for (;;) {
        sockaddr_in from{}; OnyxSocketLength fromLen=static_cast<OnyxSocketLength>(sizeof(from));
        int n=(int)recvfrom(netSocket,buffer,static_cast<int>(sizeof(buffer)-1),0,(sockaddr*)&from,&fromLen);
        if(n<=0) break; buffer[n]='\0'; std::string msg(buffer);
        if(msg.rfind("CHAT|",0)==0) {
            std::string line = msg.substr(5);
            if (!line.empty()) { chatHistory.push_back(line); if (chatHistory.size() > 6) chatHistory.erase(chatHistory.begin()); status = line; }
            continue;
        }
        if(msg.rfind("SERVER_FULL",0)==0) { status="Server is full"; disconnectMultiplayer(); continue; }
        if(msg.rfind("PLAYERS|",0)!=0) continue;
        remotePlayers.clear(); std::stringstream all(msg.substr(8)); std::string item;
        while(std::getline(all,item,';')) {
            std::stringstream row(item); std::string name,x,z;
            if(std::getline(row,name,',') && std::getline(row,x,',') && std::getline(row,z,',')) {
                if(name==playerName) continue;
                try { remotePlayers.push_back({name,std::clamp(std::stof(x),-52.f,52.f),std::clamp(std::stof(z),-52.f,52.f)}); } catch(...) {}
            }
        }
        status="Multiplayer: "+std::to_string(remotePlayers.size()+1)+" player(s) | "+serverHost+":"+std::to_string(serverPort);
    }
}
static bool ptBR() { return settings.language == 1; }
static const char* languageName() {
    static const char* names[] = {"English", "Portugues (Brasil)", "Espanol", "Francais", "Deutsch", "Italiano", "Japanese", "Korean", "Chinese (Simplified)", "Russian"};
    return names[std::clamp(settings.language, 0, 9)];
}
static const char* tr(const char* en, const char* pt) {
    if (settings.language == 0) return en;
    if (settings.language == 1) return pt;
    // Core UI translations for the ten included languages. Unknown strings safely fall back to English.
    struct Entry { const char* en; const char* es; const char* fr; const char* de; const char* it; const char* ja; const char* ko; const char* zh; const char* ru; };
    static const Entry entries[] = {
      {"LOADING ONYX SCHOOL... PLEASE WAIT", "CARGANDO ONYX SCHOOL... ESPERA", "CHARGEMENT D'ONYX SCHOOL... PATIENTEZ", "ONYX SCHOOL WIRD GELADEN... BITTE WARTEN", "CARICAMENTO ONYX SCHOOL... ATTENDERE", "ONYX SCHOOLを読み込み中...", "ONYX SCHOOL 로딩 중...", "正在加载 ONYX SCHOOL...", "ЗАГРУЗКА ONYX SCHOOL..."},
      {"MAIN MENU: ENTER=PLAY | S=SETTINGS | G=VERIFY GPU | A=GRAPHICS API | F5=SAVE F9=LOAD | T=VOICE | F3=DEBUG | M=CONNECT/DISCONNECT MULTIPLAYER | Q=QUIT", "MENU: ENTER=JUGAR | S=AJUSTES | G=VER GPU | A=API GRAFICA | F5=GUARDAR F9=CARGAR | T=VOZ | Q=SALIR", "MENU: ENTREE=JOUER | S=PARAMETRES | G=VERIFIER GPU | A=API GRAPHIQUE | F5=SAUVER F9=CHARGER | T=VOIX | Q=QUITTER", "MENÜ: ENTER=SPIELEN | S=EINSTELLUNGEN | G=GPU PRÜFEN | A=GRAFIK-API | F5=SPEICHERN F9=LADEN | T=STIMME | Q=BEENDEN", "MENU: INVIO=GIOCA | S=IMPOSTAZIONI | G=VERIFICA GPU | A=API GRAFICA | F5=SALVA F9=CARICA | T=VOCE | Q=ESCI", "メニュー: ENTER=プレイ | S=設定 | G=GPU確認 | F5=保存 F9=読込 | Q=終了", "메뉴: ENTER=플레이 | S=설정 | G=GPU 확인 | F5=저장 F9=불러오기 | Q=종료", "主菜单：ENTER=开始 | S=设置 | G=检查GPU | F5=保存 F9=加载 | Q=退出", "МЕНЮ: ENTER=ИГРАТЬ | S=НАСТРОЙКИ | G=ПРОВЕРИТЬ GPU | F5=СОХРАНИТЬ F9=ЗАГРУЗИТЬ | Q=ВЫХОД"},
      {"SETTINGS: 4=30 5=60 6=120 7=144 0=UNLIMITED | F=FPS | V=VSYNC | +/-=MOUSE | L=LANGUAGE | ESC=BACK", "AJUSTES: 4=30 5=60 6=120 7=144 0=ILIMITADO | F=FPS | V=VSYNC | +/-=RATON | L=IDIOMA | ESC=VOLVER", "PARAMETRES: 4=30 5=60 6=120 7=144 0=ILLIMITE | F=FPS | V=VSYNC | +/-=SOURIS | L=LANGUE | ESC=RETOUR", "EINSTELLUNGEN: 4=30 5=60 6=120 7=144 0=UNBEGRENZT | F=FPS | V=VSYNC | +/-=MAUS | L=SPRACHE | ESC=ZURÜCK", "IMPOSTAZIONI: 4=30 5=60 6=120 7=144 0=ILLIMITATO | F=FPS | V=VSYNC | +/-=MOUSE | L=LINGUA | ESC=INDIETRO", "設定: 4=30 5=60 6=120 7=144 0=無制限 | F=FPS | V=同期 | L=言語 | ESC=戻る", "설정: 4=30 5=60 6=120 7=144 0=무제한 | F=FPS | V=동기화 | L=언어 | ESC=뒤로", "设置：4=30 5=60 6=120 7=144 0=无限 | F=FPS | V=垂直同步 | L=语言 | ESC=返回", "НАСТРОЙКИ: 4=30 5=60 6=120 7=144 0=БЕЗ ЛИМИТА | F=FPS | V=VSYNC | L=ЯЗЫК | ESC=НАЗАД"},
      {"GRAPHICS: A=OPENGL 2.1 | B=VULKAN 1.2 CHECK | 1=LOW 2=MEDIUM 3=HIGH 4=ULTRA | ESC=BACK", "GRAFICOS: A=OPENGL 2.1 | B=COMPROBAR VULKAN 1.2 | 1=BAJO 2=MEDIO 3=ALTO 4=ULTRA | ESC=VOLVER", "GRAPHIQUES: A=OPENGL 2.1 | B=VERIFIER VULKAN 1.2 | 1=BAS 2=MOYEN 3=HAUT 4=ULTRA | ESC=RETOUR", "GRAFIK: A=OPENGL 2.1 | B=VULKAN 1.2 PRÜFEN | 1=NIEDRIG 2=MITTEL 3=HOCH 4=ULTRA | ESC=ZURÜCK", "GRAFICA: A=OPENGL 2.1 | B=VERIFICA VULKAN 1.2 | 1=BASSA 2=MEDIA 3=ALTA 4=ULTRA | ESC=INDIETRO", "グラフィック: A=OPENGL 2.1 | B=VULKAN確認 | ESC=戻る", "그래픽: A=OPENGL 2.1 | B=VULKAN 확인 | ESC=뒤로", "图形：A=OPENGL 2.1 | B=检查VULKAN 1.2 | ESC=返回", "ГРАФИКА: A=OPENGL 2.1 | B=ПРОВЕРИТЬ VULKAN 1.2 | ESC=НАЗАД"},
      {"GPU VERIFY: DETAILS PRINTED TO TERMINAL | ENTER/ESC=BACK", "VER GPU: DETALLES EN TERMINAL | ENTER/ESC=VOLVER", "GPU: DETAILS DANS LE TERMINAL | ENTREE/ESC=RETOUR", "GPU-PRÜFUNG: DETAILS IM TERMINAL | ENTER/ESC=ZURÜCK", "GPU: DETTAGLI NEL TERMINALE | INVIO/ESC=INDIETRO", "GPU確認: 詳細は端末 | ENTER/ESC=戻る", "GPU 확인: 자세한 내용은 터미널 | ENTER/ESC=뒤로", "GPU检查：详情见终端 | ENTER/ESC=返回", "ПРОВЕРКА GPU: ПОДРОБНОСТИ В ТЕРМИНАЛЕ | ENTER/ESC=НАЗАД"},
      {"DEBUG MENU: 1=FPS 2=RESET PLAYER 3=SAVE 4=LOAD 5=GPU CHECK 6=QUALITY | F3/ESC=BACK", "DEBUG: 1=FPS 2=REINICIAR JUGADOR 3=GUARDAR 4=CARGAR 5=GPU 6=CALIDAD | F3/ESC=VOLVER", "DEBUG: 1=FPS 2=REINITIALISER JOUEUR 3=SAUVER 4=CHARGER 5=GPU 6=QUALITE | F3/ESC=RETOUR", "DEBUG: 1=FPS 2=SPIELER ZURÜCKSETZEN 3=SPEICHERN 4=LADEN 5=GPU 6=QUALITÄT | F3/ESC=ZURÜCK", "DEBUG: 1=FPS 2=RESET GIOCATORE 3=SALVA 4=CARICA 5=GPU 6=QUALITA | F3/ESC=INDIETRO", "デバッグ: 1=FPS 2=位置リセット 3=保存 4=読込 5=GPU 6=品質 | F3/ESC=戻る", "디버그: 1=FPS 2=플레이어 초기화 3=저장 4=불러오기 5=GPU 6=품질 | F3/ESC=뒤로", "调试：1=FPS 2=重置玩家 3=保存 4=加载 5=GPU 6=画质 | F3/ESC=返回", "ОТЛАДКА: 1=FPS 2=СБРОС ИГРОКА 3=СОХРАНИТЬ 4=ЗАГРУЗИТЬ 5=GPU 6=КАЧЕСТВО | F3/ESC=НАЗАД"},
      {"PLAYING: WASD MOVE | MOUSE LOOK | T=TALK | F3=DEBUG | F5=SAVE | F9=LOAD | ESC=MENU", "JUGANDO: WASD=MOVER | RATON=CAMARA | T=VOZ | F3=DEBUG | F5=GUARDAR | F9=CARGAR | ESC=MENU", "JEU: WASD=BOUGER | SOURIS=REGARDER | T=PARLER | F3=DEBUG | F5=SAUVER | F9=CHARGER | ESC=MENU", "SPIEL: WASD=BEWEGEN | MAUS=UMSEHEN | T=SPRECHEN | F3=DEBUG | F5=SPEICHERN | F9=LADEN | ESC=MENÜ", "GIOCO: WASD=MOVIMENTO | MOUSE=GUARDA | T=PARLA | F3=DEBUG | F5=SALVA | F9=CARICA | ESC=MENU", "プレイ中: WASD移動 | マウス視点 | F3=デバッグ | F5=保存 | F9=読込 | ESC=メニュー", "플레이 중: WASD 이동 | 마우스 시점 | F3=디버그 | F5=저장 | F9=불러오기 | ESC=메뉴", "游戏中：WASD移动 | 鼠标视角 | F3=调试 | F5=保存 | F9=加载 | ESC=菜单", "ИГРА: WASD ДВИЖЕНИЕ | МЫШЬ=ОБЗОР | F3=ОТЛАДКА | F5=СОХРАНИТЬ | F9=ЗАГРУЗИТЬ | ESC=МЕНЮ"}
    };
    for (const auto& e : entries) if (std::string(en) == e.en) {
        switch(settings.language) { case 2:return e.es; case 3:return e.fr; case 4:return e.de; case 5:return e.it; case 6:return e.ja; case 7:return e.ko; case 8:return e.zh; case 9:return e.ru; default:break; }
    }
    return en;
}
static const char* dialogueEN[] = {"Hello! Welcome to Onyx School.", "The classroom is ready. Explore with WASD.", "Press T to hear another voice line."};
static const char* dialoguePT[] = {"Ola! Bem-vindo ao Onyx School.", "A sala de aula esta pronta. Explore usando W, A, S e D.", "Pressione T para ouvir outra fala."};
static const char* voiceLine() { return ptBR() ? dialoguePT[dialogueIndex] : dialogueEN[dialogueIndex]; }
static const int dialogueCount = 3;
static std::string xmlValue(const std::string& xml, const std::string& tag, const std::string& fallback) {
    const std::string a="<"+tag+">", b="</"+tag+">"; auto p=xml.find(a); if(p==std::string::npos) return fallback; p+=a.size(); auto e=xml.find(b,p); return e==std::string::npos?fallback:xml.substr(p,e-p);
}
static void saveSettings() {
    std::ofstream f("settings.xml"); if(!f) return;
    f << "<?xml version=\"1.0\"?>\n<OnyxSchoolSettings>\n"
      << "<MaxFPS>"<<settings.maxFPS<<"</MaxFPS>\n<ShowFPS>"<<settings.showFPS<<"</ShowFPS>\n"
      << "<VSync>"<<settings.vsync<<"</VSync>\n<Fullscreen>"<<settings.fullscreen<<"</Fullscreen>\n<ShowPerformanceOverlay>"<<settings.showPerformanceOverlay<<"</ShowPerformanceOverlay>\n"
      << "<Sensitivity>"<<settings.sensitivity<<"</Sensitivity>\n<Quality>"<<settings.quality<<"</Quality>\n"
      << "<GraphicsAPI>"<<settings.graphicsAPI<<"</GraphicsAPI>\n<Language>"<<settings.language<<"</Language>\n<TutorialCompleted>"<<tutorialCompleted<<"</TutorialCompleted>\n</OnyxSchoolSettings>\n";
}
static void loadSettings() {
    std::ifstream f("settings.xml"); if(!f) { saveSettings(); return; }
    std::stringstream ss; ss<<f.rdbuf(); auto x=ss.str();
    try { settings.maxFPS=std::clamp(std::stoi(xmlValue(x,"MaxFPS","60")),0,1000); settings.showFPS=std::stoi(xmlValue(x,"ShowFPS","1"))!=0; settings.vsync=std::stoi(xmlValue(x,"VSync","1"))!=0; settings.fullscreen=std::stoi(xmlValue(x,"Fullscreen","0"))!=0; settings.showPerformanceOverlay=std::stoi(xmlValue(x,"ShowPerformanceOverlay","1"))!=0; settings.sensitivity=std::clamp(std::stof(xmlValue(x,"Sensitivity","0.12")),0.01f,1.0f); settings.quality=std::clamp(std::stoi(xmlValue(x,"Quality","1")),0,3); settings.graphicsAPI=std::clamp(std::stoi(xmlValue(x,"GraphicsAPI","0")),0,1); settings.language=std::clamp(std::stoi(xmlValue(x,"Language","1")),0,9); tutorialCompleted=std::stoi(xmlValue(x,"TutorialCompleted","0"))!=0; } catch(...) { settings=Settings{}; tutorialCompleted=false; }
}
static void saveGame() {
    std::ofstream f("save_data.xml"); if(!f) { status="SAVE FAILED: cannot write save_data.xml"; return; }
    f << "<?xml version=\"1.0\"?>\n<OnyxSchoolSave>\n<X>"<<playerX<<"</X>\n<Z>"<<playerZ<<"</Z>\n<Yaw>"<<yaw<<"</Yaw>\n<Pitch>"<<pitch<<"</Pitch>\n<DialogueIndex>"<<dialogueIndex<<"</DialogueIndex>\n<DayNumber>"<<dayNumber<<"</DayNumber>\n<DayElapsedSeconds>"<<dayElapsedSeconds<<"</DayElapsedSeconds>\n<MainDoorOpen>"<<mainDoorOpen<<"</MainDoorOpen>\n<RoomsVisited>"<<roomsVisited<<"</RoomsVisited>\n</OnyxSchoolSave>\n";
    status="GAME SAVED: save_data.xml";
}
static void loadGame() {
    std::ifstream f("save_data.xml"); if(!f) { status="NO SAVE FOUND: save_data.xml"; return; }
    std::stringstream ss; ss<<f.rdbuf(); auto x=ss.str();
    try { playerX=std::clamp(std::stof(xmlValue(x,"X","0")),-52.f,52.f); playerZ=std::clamp(std::stof(xmlValue(x,"Z","5")),-52.f,52.f); yaw=std::stof(xmlValue(x,"Yaw","0")); pitch=std::clamp(std::stof(xmlValue(x,"Pitch","0")),-85.f,85.f); dialogueIndex=std::clamp(std::stoi(xmlValue(x,"DialogueIndex","0")),0,dialogueCount-1); dayNumber=std::max(1,std::stoi(xmlValue(x,"DayNumber","1"))); dayElapsedSeconds=std::clamp(std::stof(xmlValue(x,"DayElapsedSeconds","0")),0.f,360.f); mainDoorOpen=std::stoi(xmlValue(x,"MainDoorOpen","0"))!=0; roomsVisited=std::clamp(std::stoi(xmlValue(x,"RoomsVisited","0")),0,20); std::fill(visitedRooms,visitedRooms+20,false); for(int i=0;i<roomsVisited;i++) visitedRooms[i]=true; status="SAVE LOADED"; }
    catch(...) { status="SAVE FILE INVALID"; }
}
static void speak(const char* line) {
    // Optional system TTS. Install espeak-ng on Linux; only built-in lines are spoken.
    const char* voice = settings.language==1 ? "pt-br" : settings.language==2 ? "es" : settings.language==3 ? "fr" : settings.language==4 ? "de" : settings.language==5 ? "it" : settings.language==9 ? "ru" : "en-us";
    std::string cmd=std::string("espeak-ng -v ")+voice+" "+"\""+std::string(line)+"\" >/dev/null 2>&1 &";
    std::system(cmd.c_str());
}

static const char* qualityName() {
    static const char* names[] = {"LOW", "MEDIUM", "HIGH", "ULTRA"};
    return names[std::clamp(settings.quality, 0, 3)];
}
static const char* apiName() { return settings.graphicsAPI == 0 ? "OpenGL 2.1" : "Vulkan 1.2 (check)"; }

static void setTitle(const std::string& extra = "") {
    char title[512];
    std::snprintf(title, sizeof(title), "Onyx School | %s | Quality: %s | FPS: %s | VSync: %s%s%s",
        apiName(), qualityName(), settings.showFPS ? std::to_string((int)fps).c_str() : "hidden",
        settings.vsync ? "ON" : "OFF", extra.empty() ? "" : " | ", extra.c_str());
    SDL_SetWindowTitle(window, title);
}
static void resizeGL(int w, int h) {
    width = std::max(w, 1); height = std::max(h, 1);
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    double aspect = static_cast<double>(width) / height;
    glFrustum(-aspect * 0.08, aspect * 0.08, -0.08, 0.08, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW);
}
static void quad(float x1,float y1,float z1,float x2,float y2,float z2,
                 float x3,float y3,float z3,float x4,float y4,float z4,
                 float r,float g,float b) {
    glColor3f(r,g,b); glBegin(GL_QUADS);
    glVertex3f(x1,y1,z1); glVertex3f(x2,y2,z2); glVertex3f(x3,y3,z3); glVertex3f(x4,y4,z4); glEnd();
}
static void cube(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b) {
    float x1=x-sx/2,x2=x+sx/2,y1=y-sy/2,y2=y+sy/2,z1=z-sz/2,z2=z+sz/2;
    quad(x1,y1,z2,x2,y1,z2,x2,y2,z2,x1,y2,z2,r,g,b);
    quad(x2,y1,z1,x1,y1,z1,x1,y2,z1,x2,y2,z1,r*.7f,g*.7f,b*.7f);
    quad(x1,y1,z1,x1,y1,z2,x1,y2,z2,x1,y2,z1,r*.8f,g*.8f,b*.8f);
    quad(x2,y1,z2,x2,y1,z1,x2,y2,z1,x2,y2,z2,r*.9f,g*.9f,b*.9f);
    quad(x1,y2,z2,x2,y2,z2,x2,y2,z1,x1,y2,z1,std::min(r*1.1f,1.f),std::min(g*1.1f,1.f),std::min(b*1.1f,1.f));
    quad(x1,y1,z1,x2,y1,z1,x2,y1,z2,x1,y1,z2,r*.6f,g*.6f,b*.6f);
}
// Optional FBX avatar loading via Assimp. Put the model at assets/player.fbx.
#if ONYX_HAS_ASSIMP
static Assimp::Importer playerImporter;
static const aiScene* playerScene = nullptr;
static bool playerModelAttempted = false;
static GLuint playerDiffuseTexture = 0;
static bool playerTextureAttempted = false;
static GLuint loadPlayerDiffuseTexture() {
    if (playerTextureAttempted) return playerDiffuseTexture;
    playerTextureAttempted = true;
#if ONYX_HAS_PNG
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, "assets/T_Player_D.png")) {
        std::fprintf(stderr, "Texture not loaded (assets/T_Player_D.png): %s\n", image.message);
        return 0;
    }
    image.format = PNG_FORMAT_RGBA;
    std::vector<unsigned char> pixels(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr)) {
        std::fprintf(stderr, "PNG decode failed: %s\n", image.message);
        png_image_free(&image);
        return 0;
    }
    glGenTextures(1, &playerDiffuseTexture);
    glBindTexture(GL_TEXTURE_2D, playerDiffuseTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, static_cast<GLsizei>(image.width), static_cast<GLsizei>(image.height), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    std::fprintf(stderr, "Loaded player texture assets/T_Player_D.png (%u x %u)\n", image.width, image.height);
    png_image_free(&image);
#else
    std::fprintf(stderr, "PNG support disabled; install libpng-dev and rebuild to load T_Player_D.png\n");
#endif
    return playerDiffuseTexture;
}
static void drawImportedNode(const aiNode* node, const aiScene* scene) {
    glPushMatrix();
    aiMatrix4x4 m = node->mTransformation;
    aiVector3D scaling, position; aiQuaternion rotation; m.Decompose(scaling, rotation, position);
    aiMatrix4x4 rot(rotation.GetMatrix());
    glTranslatef(position.x, position.y, position.z);
    glMultMatrixf(reinterpret_cast<const GLfloat*>(&rot));
    glScalef(scaling.x, scaling.y, scaling.z);
    for (unsigned int n=0; n<node->mNumMeshes; ++n) {
        const aiMesh* mesh = scene->mMeshes[node->mMeshes[n]];
        if (mesh->mMaterialIndex < scene->mNumMaterials) {
            aiColor3D c(0.72f,0.76f,0.82f);
            scene->mMaterials[mesh->mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE,c);
            glColor3f(c.r,c.g,c.b);
        }
        const GLuint texture = loadPlayerDiffuseTexture();
        if (texture && mesh->HasTextureCoords(0)) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texture);
            glColor3f(1.f,1.f,1.f);
        } else {
            glDisable(GL_TEXTURE_2D);
        }
        glBegin(GL_TRIANGLES);
        for (unsigned int f=0; f<mesh->mNumFaces; ++f) {
            const aiFace& face=mesh->mFaces[f];
            for (unsigned int j=0; j<face.mNumIndices; ++j) {
                unsigned int idx=face.mIndices[j];
                if (mesh->HasNormals()) glNormal3f(mesh->mNormals[idx].x,mesh->mNormals[idx].y,mesh->mNormals[idx].z);
                if (texture && mesh->HasTextureCoords(0)) glTexCoord2f(mesh->mTextureCoords[0][idx].x, mesh->mTextureCoords[0][idx].y);
                glVertex3f(mesh->mVertices[idx].x,mesh->mVertices[idx].y,mesh->mVertices[idx].z);
            }
        }
        glEnd();
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
    }
    for (unsigned int i=0; i<node->mNumChildren; ++i) drawImportedNode(node->mChildren[i],scene);
    glPopMatrix();
}
static bool drawPlayerFBX(float x,float y,float z) {
    if (!playerModelAttempted) {
        playerModelAttempted=true;
        playerScene=playerImporter.ReadFile("assets/player.fbx", aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_GenSmoothNormals | aiProcess_ImproveCacheLocality | aiProcess_PreTransformVertices);
        if (!playerScene) std::fprintf(stderr,"[Onyx] FBX not loaded (assets/player.fbx): %s\n",playerImporter.GetErrorString());
    }
    if (!playerScene || !playerScene->mRootNode) return false;
    glPushMatrix(); glTranslatef(x,y,z); glScalef(0.01f,0.01f,0.01f);
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); glEnable(GL_COLOR_MATERIAL);
    drawImportedNode(playerScene->mRootNode,playerScene);
    glDisable(GL_COLOR_MATERIAL); glDisable(GL_LIGHT0); glDisable(GL_LIGHTING);
    glPopMatrix(); return true;
}
#else
static bool drawPlayerFBX(float,float,float) { return false; }
#endif


static void drawPanel(float x,float y,float w,float h,float r,float g,float b);
static void drawCollisionOverlay();
static void sphere(float x,float y,float z,float radius,float r,float g,float b) {
    glColor3f(r,g,b);
    static const int ringLevels[4]={8,10,14,18};
    static const int sliceLevels[4]={12,16,20,28};
    const int level=std::clamp(settings.quality,0,3);
    const int rings=ringLevels[level], slices=sliceLevels[level];
    for(int i=0;i<rings;i++) {
        float lat0=-1.5707963f+3.1415926f*i/rings, lat1=-1.5707963f+3.1415926f*(i+1)/rings;
        glBegin(GL_TRIANGLE_STRIP);
        for(int j=0;j<=slices;j++) {
            float lon=6.2831853f*j/slices;
            float c=std::cos(lon), sn=std::sin(lon);
            glNormal3f(std::cos(lat0)*c,std::sin(lat0),std::cos(lat0)*sn);
            glVertex3f(x+radius*std::cos(lat0)*c,y+radius*std::sin(lat0),z+radius*std::cos(lat0)*sn);
            glNormal3f(std::cos(lat1)*c,std::sin(lat1),std::cos(lat1)*sn);
            glVertex3f(x+radius*std::cos(lat1)*c,y+radius*std::sin(lat1),z+radius*std::cos(lat1)*sn);
        }
        glEnd();
    }
}
static void ellipsoid(float x,float y,float z,float rx,float ry,float rz,float r,float g,float b) {
    glPushMatrix(); glTranslatef(x,y,z); glScalef(rx,ry,rz); sphere(0,0,0,1.f,r,g,b); glPopMatrix();
}
static void drawStudent(float x,float z,float shirtR,float shirtG,float shirtB,float walkPhase) {
    glPushMatrix();
    glTranslatef(x,0.f,z);
    glEnable(GL_COLOR_MATERIAL);
    // Rounded torso, neck and head; oval limbs avoid the old cuboid mannequin look.
    ellipsoid(0.f,1.03f,0.f,.34f,.51f,.23f,shirtR,shirtG,shirtB);
    ellipsoid(0.f,1.52f,0.f,.14f,.16f,.14f,.78f,.48f,.35f);
    ellipsoid(0.f,1.82f,0.f,.25f,.29f,.24f,.86f,.68f,.53f);
    ellipsoid(0.f,2.00f,-.015f,.255f,.15f,.25f,.22f,.13f,.08f); // hair cap
    ellipsoid(-.095f,1.84f,-.208f,.035f,.045f,.018f,.08f,.07f,.06f);
    ellipsoid(.095f,1.84f,-.208f,.035f,.045f,.018f,.08f,.07f,.06f);
    float swing=std::sin(walkPhase)*.10f;
    ellipsoid(-.40f,.98f+swing,0.f,.12f,.38f,.12f,.82f,.59f,.43f);
    ellipsoid(.40f,.98f-swing,0.f,.12f,.38f,.12f,.82f,.59f,.43f);
    ellipsoid(-.14f,.36f+swing,0.f,.145f,.38f,.15f,.15f,.17f,.22f);
    ellipsoid(.14f,.36f-swing,0.f,.145f,.38f,.15f,.15f,.17f,.22f);
    ellipsoid(-.14f,.08f+swing,.03f,.18f,.09f,.24f,.12f,.10f,.09f);
    ellipsoid(.14f,.08f-swing,.03f,.18f,.09f,.24f,.12f,.10f,.09f);
    glDisable(GL_COLOR_MATERIAL);
    glPopMatrix();
}

static void saveScreenshot() {
    std::vector<unsigned char> pixels((size_t)width*(size_t)height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadBuffer(GL_BACK);
    glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    std::string filename="screenshot_"+std::to_string((unsigned long long)SDL_GetTicks64())+".ppm";
    std::ofstream out(filename,std::ios::binary);
    if(!out) { status="Screenshot failed: cannot write file"; return; }
    out << "P6\n" << width << " " << height << "\n255\n";
    for(int y=height-1;y>=0;--y) out.write(reinterpret_cast<const char*>(pixels.data()+(size_t)y*width*3),(std::streamsize)width*3);
    status="Screenshot saved: "+filename;
    std::printf("Screenshot saved: %s\n",filename.c_str());
}
#if ONYX_HAS_TTF
struct CachedOverlayText { GLuint texture=0; int width=0; int height=0; };
static std::map<std::string,CachedOverlayText> overlayTextCache;
static void drawOverlayText(const std::string& text,int x,int y,SDL_Color color) {
    if(!overlayFont || text.empty()) return;
    std::string key=text+"#"+std::to_string(color.r)+","+std::to_string(color.g)+","+std::to_string(color.b)+","+std::to_string(color.a);
    auto it=overlayTextCache.find(key);
    if(it==overlayTextCache.end()) {
        SDL_Surface* surface=TTF_RenderUTF8_Blended(overlayFont,text.c_str(),color);
        if(!surface) return;
        SDL_Surface* rgba=SDL_ConvertSurfaceFormat(surface,SDL_PIXELFORMAT_RGBA32,0); SDL_FreeSurface(surface);
        if(!rgba) return;
        CachedOverlayText item; item.width=rgba->w; item.height=rgba->h;
        glGenTextures(1,&item.texture); glBindTexture(GL_TEXTURE_2D,item.texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,rgba->w,rgba->h,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba->pixels);
        SDL_FreeSurface(rgba);
        if(overlayTextCache.size()>=512) {
            for(const auto& entry:overlayTextCache) if(entry.second.texture) glDeleteTextures(1,&entry.second.texture);
            overlayTextCache.clear();
        }
        it=overlayTextCache.emplace(key,item).first;
    }
    const CachedOverlayText& item=it->second;
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity(); glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glColor4f(1,1,1,1);
    glBindTexture(GL_TEXTURE_2D,item.texture);
    glBegin(GL_QUADS); glTexCoord2f(0,0); glVertex2f((float)x,(float)y); glTexCoord2f(1,0); glVertex2f((float)(x+item.width),(float)y); glTexCoord2f(1,1); glVertex2f((float)(x+item.width),(float)(y+item.height)); glTexCoord2f(0,1); glVertex2f((float)x,(float)(y+item.height)); glEnd();
    glBindTexture(GL_TEXTURE_2D,0); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D); glEnable(GL_DEPTH_TEST); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}
static void clearOverlayTextCache() {
    for(const auto& entry:overlayTextCache) if(entry.second.texture) glDeleteTextures(1,&entry.second.texture);
    overlayTextCache.clear();
}
#endif
static void drawChatOverlay() {
#if ONYX_HAS_TTF
    if(!overlayFont || screen!=Screen::Playing) return;
    int count=(int)chatHistory.size();
    if(count>0) {
        drawPanel(12.0f,(float)height-35.0f-count*23.0f,460.0f,28.0f+count*23.0f,.02f,.03f,.05f);
        for(int i=0;i<count;i++) drawOverlayText(chatHistory[(size_t)i],22,height-31-count*23+i*23,{255,255,255,255});
    }
    if(chatInputActive) { drawPanel(12.0f,(float)height-62.0f,600.0f,38.0f,.02f,.03f,.05f); drawOverlayText("CHAT> "+chatInput+"_",22,height-54,{255,235,160,255}); }
    drawOverlayText("Players: "+std::to_string(remotePlayers.size()+1)+" | ENTER chat | F12 screenshot | E interact/kick ball",12,12,{255,255,255,255});
#endif
}

static void drawSchoolCampus() {
    glClearColor(0.48f,0.68f,0.82f,1.f); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glRotatef(-pitch,1,0,0); glRotatef(-yaw,0,1,0); glTranslatef(-playerX,-(1.65f+jumpHeight),-playerZ);
    // Campus grounds and central paved paths
    quad(-60,0,-60,60,0,-60,60,0,60,-60,0,60,.22f,.42f,.20f);
    quad(-8,.012f,-55,8,.012f,-55,8,.012f,55,-8,.012f,55,.55f,.54f,.50f);
    quad(-55,.014f,-8,55,.014f,-8,55,.014f,8,-55,.014f,8,.55f,.54f,.50f);
    // Building shells are separate wall segments instead of solid cubes, so interiors are visible and enterable.
    const float wallH=4.6f, wallT=.35f;
    cube(0,wallH/2.f,-32,32,wallH,wallT,.78f,.76f,.68f); // main rear wall
    cube(-16,wallH/2.f,-28.5f,wallT,wallH,7.f,.72f,.74f,.70f);
    cube(16,wallH/2.f,-28.5f,wallT,wallH,7.f,.72f,.74f,.70f);
    cube(-16,wallH/2.f,-8.8f,wallT,wallH,1.6f,.72f,.74f,.70f);
    cube(16,wallH/2.f,-8.8f,wallT,wallH,1.6f,.72f,.74f,.70f);
    cube(-8.75f,wallH/2.f,-8,14.5f,wallH,wallT,.78f,.76f,.68f);
    cube(8.75f,wallH/2.f,-8,14.5f,wallH,wallT,.78f,.76f,.68f);
    // West and east wings are open-sided toward the corridor, with solid outer/rear/front walls.
    cube(-28,wallH/2.f,-4,wallT,wallH,42,.72f,.74f,.70f);
    cube(28,wallH/2.f,-4,wallT,wallH,42,.72f,.74f,.70f);
    cube(-22,wallH/2.f,-25,12,wallH,wallT,.72f,.74f,.70f);
    cube(-22,wallH/2.f,17,12,wallH,wallT,.72f,.74f,.70f);
    cube(22,wallH/2.f,-25,12,wallH,wallT,.72f,.74f,.70f);
    cube(22,wallH/2.f,17,12,wallH,wallT,.72f,.74f,.70f);
    // Flat roofs / facade bands; removed opaque building cores so rooms render correctly.
    cube(0,4.65f,-20,32,.18f,24,.35f,.22f,.16f);
    cube(-22,4.65f,-4,12,.18f,42,.35f,.22f,.16f);
    cube(22,4.65f,-4,12,.18f,42,.35f,.22f,.16f);
    for(int i=0;i<8;i++) { float x=-14.f+i*4.f; cube(x,2.8f,-7.85f,2.2f,1.5f,.08f,.25f,.62f,.78f); }
    // Exterior wing windows (inner corridor openings are intentionally left clear).
    for(int i=0;i<7;i++) { float z=-20.f+i*5.5f; cube(-27.78f,2.8f,z,.08f,1.5f,2.2f,.25f,.62f,.78f); cube(27.78f,2.8f,z,.08f,1.5f,2.2f,.25f,.62f,.78f); }
    // Interior floor planes: the player can explore a large connected school layout
    quad(-15,.03f,-30,15,.03f,-30,15,.03f,-9,-15,.03f,-9,.66f,.63f,.55f);
    quad(-27,.03f,-24,-17,.03f,-24,-17,.03f,16,-27,.03f,16,.66f,.63f,.55f);
    quad(17,.03f,-24,27,.03f,-24,27,.03f,16,17,.03f,16,.66f,.63f,.55f);
    // Classroom: desks, chairs and boards in the north wing
    cube(0,2.7f,-30.7f,7,1.6f,.12f,.04f,.22f,.10f);
    for(int row=0;row<3;row++) for(int col=0;col<5;col++) {
        float x=-11.f+col*5.5f, z=-25.f+row*5.f;
        cube(x,.85f,z,1.8f,.16f,1.15f,.55f,.30f,.13f);
        cube(x-.72f,.43f,z-.38f,.12f,.8f,.12f,.25f,.22f,.18f);
        cube(x+.72f,.43f,z-.38f,.12f,.8f,.12f,.25f,.22f,.18f);
        cube(x,.55f,z+1.f,.65f,.85f,.55f,.18f,.30f,.65f);
    }
    // Library in the west wing: long shelves and reading tables
    for(int i=0;i<5;i++) {
        float z=-19.f+i*6.5f;
        cube(-23,1.5f,z,1.1f,3.f,4.8f,.42f,.23f,.10f);
        for(int j=0;j<4;j++) cube(-22.35f,.55f+j*.65f,z, .18f,.45f,4.2f,.12f+.04f*(j%2),.25f,.55f);
    }
    for(int i=0;i<3;i++) { float z=-15.f+i*9.f; cube(-20,.85f,z,3.8f,.15f,1.5f,.48f,.30f,.16f); cube(-20,.48f,z+.55f,.12f,.8f,.12f,.22f,.22f,.20f); }
    // Science lab in the east wing: lab benches, bottles and cabinets
    for(int i=0;i<4;i++) { float z=-18.f+i*8.f; cube(22,.95f,z,3.8f,.18f,1.8f,.30f,.38f,.42f); cube(21.1f,1.25f,z,.25f,.45f,.25f,.10f,.65f,.25f); cube(22,1.25f,z+.45f,.25f,.45f,.25f,.2f,.55f,.75f); }
    cube(26,1.4f,9.f,1.f,2.8f,5.f,.45f,.35f,.22f);
    // Cafeteria shell; a gap on the east side provides a walkable entrance.
    cube(-25,2.2f,20,22,4.4f,.35f,.83f,.78f,.60f);
    cube(-25,2.2f,36,22,4.4f,.35f,.83f,.78f,.60f);
    cube(-36,2.2f,23, .35f,4.4f,6.f,.83f,.78f,.60f);
    cube(-36,2.2f,33, .35f,4.4f,6.f,.83f,.78f,.60f);
    cube(-14,2.2f,23, .35f,4.4f,6.f,.83f,.78f,.60f);
    cube(-14,2.2f,33, .35f,4.4f,6.f,.83f,.78f,.60f);
    cube(-25,4.45f,28,22,.2f,16,.36f,.22f,.14f);
    for(int row=0;row<3;row++) for(int col=0;col<3;col++) {
        float x=-32.f+col*7.f, z=23.f+row*5.f;
        cube(x,.9f,z,3.f,.16f,1.4f,.56f,.28f,.12f);
        for(int k=-1;k<=1;k+=2) cube(x+k*1.7f,.5f,z,.12f,.8f,.12f,.22f,.22f,.20f);
    }
    // Gym shell; the west side remains open between two wall segments for access.
    cube(26,2.8f,19,23,5.6f,.35f,.72f,.72f,.70f);
    cube(26,2.8f,39,23,5.6f,.35f,.72f,.72f,.70f);
    cube(37.5f,2.8f,29,.35f,5.6f,20,.72f,.72f,.70f);
    cube(14.5f,2.8f,22.5f,.35f,5.6f,7.f,.72f,.72f,.70f);
    cube(14.5f,2.8f,35.5f,.35f,5.6f,7.f,.72f,.72f,.70f);
    quad(15,.04f,19,37,.04f,19,37,.04f,39,15,.04f,39,.72f,.48f,.28f);
    quad(25.8f,.06f,19,26.2f,.06f,19,26.2f,.06f,39,25.8f,.06f,39,.95f,.9f,.75f);
    quad(15,.06f,28.8f,37,.06f,28.8f,37,.06f,29.2f,15,.06f,29.2f,.95f,.9f,.75f);
    cube(18,2.8f,28, .15f,3.f,.15f,.15f,.15f,.15f); cube(18.7f,3.8f,28,1.4f,.08f,1.1f,.9f,.9f,.85f);
    cube(34,2.8f,28, .15f,3.f,.15f,.15f,.15f,.15f); cube(33.3f,3.8f,28,1.4f,.08f,1.1f,.9f,.9f,.85f);
    // Main entrance: a usable door with a visible opening/closing state.
    cube(-1.65f,1.4f,-7.85f,.5f,2.8f,.5f,.68f,.66f,.58f);
    cube(1.65f,1.4f,-7.85f,.5f,2.8f,.5f,.68f,.66f,.58f);
    cube(0,2.85f,-7.85f,3.8f,.45f,.5f,.68f,.66f,.58f);
    glPushMatrix();
    glTranslatef(-1.35f,0,-8.0f);
    glRotatef(mainDoorOpen?82.f:0.f,0.f,1.f,0.f);
    cube(1.35f,1.48f,0.f,2.7f,2.85f,.16f,.36f,.20f,.12f);
    cube(2.32f,1.45f,-.09f,.08f,.22f,.08f,.9f,.72f,.18f); // handle
    glPopMatrix();
    cube(0,.3f,4.f,8.f,.35f,2.f,.60f,.58f,.52f);
    cube(-3,.8f,4.f,.2f,1.3f,.2f,.18f,.18f,.18f); cube(3,.8f,4.f,.2f,1.3f,.2f,.18f,.18f,.18f);
    for(int i=0;i<4;i++) { float x=-5.f+i*3.3f; cube(x,.65f,12.f,2.5f,.15f,.55f,.38f,.22f,.10f); }
    // Trees around campus
    for(int i=0;i<12;i++) { float x=-48.f+(i%6)*19.f; float z=-42.f+(i/6)*82.f; cube(x,1.2f,z,.5f,2.4f,.5f,.34f,.20f,.08f); cube(x,3.f,z,2.8f,2.8f,2.8f,.12f,.42f,.16f); }
    // Soccer/basketball-style play ball in the gym area. Press E nearby to kick it.
    Uint64 nowBall=SDL_GetTicks64(); float ballDt=gameBallTick?std::min(.05f,(nowBall-gameBallTick)/1000.0f):0.016f; gameBallTick=nowBall;
    gameBallX+=gameBallVX*ballDt; gameBallZ+=gameBallVZ*ballDt; gameBallVX*=std::pow(.12f,ballDt); gameBallVZ*=std::pow(.12f,ballDt);
    gameBallX=std::clamp(gameBallX,14.0f,36.0f); gameBallZ=std::clamp(gameBallZ,19.0f,39.0f);
    sphere(gameBallX,.38f,gameBallZ,.38f,.95f,.32f,.08f);
    // Student NPCs patrol between waypoints; dialogue is intentionally disabled in this prototype.
    const float botBaseX[3]={-14.0f,7.0f,-30.0f}; const float botBaseZ[3]={-2.0f,13.0f,25.0f};
    const float tm=(float)SDL_GetTicks64()/1000.0f;
    for(int i=0;i<3;i++) {
        float bx=botBaseX[i]+std::sin(tm*.45f+i*2.0f)*3.0f;
        float bz=botBaseZ[i]+std::cos(tm*.35f+i)*2.5f;
        drawStudent(bx,bz,.18f+.18f*i,.38f,.78f-.12f*i,tm*.7f+i*1.7f);
        // Small rounded backpack.
        ellipsoid(bx,.98f,bz+.22f,.19f,.30f,.12f,.12f,.18f,.28f);
    }
    // Networked students are 3D avatars shown relative to the local camera.
    for (const auto& rp : remotePlayers) {
        // FBX model when available; rounded student is the safe fallback.
        if (!drawPlayerFBX(rp.x, 0.0f, rp.z)) {
            drawStudent(rp.x,rp.z,.75f,.22f,.18f,(float)SDL_GetTicks64()/700.f);
        }
    }
    drawCollisionOverlay();
}
static void drawCollisionOverlay() {
    if(!debugEnabled) return;
    GLboolean lightingWasEnabled=glIsEnabled(GL_LIGHTING);
    GLboolean textureWasEnabled=glIsEnabled(GL_TEXTURE_2D);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glLineWidth(2.f); glColor3f(1.f,.15f,.12f);
    glBegin(GL_LINES);
    for(const auto& b:collisionBoxes()) {
        const float y0=.055f, y1=b.maxY;
        // Bottom and top rectangles.
        glVertex3f(b.minX,y0,b.minZ); glVertex3f(b.maxX,y0,b.minZ);
        glVertex3f(b.maxX,y0,b.minZ); glVertex3f(b.maxX,y0,b.maxZ);
        glVertex3f(b.maxX,y0,b.maxZ); glVertex3f(b.minX,y0,b.maxZ);
        glVertex3f(b.minX,y0,b.maxZ); glVertex3f(b.minX,y0,b.minZ);
        glVertex3f(b.minX,y1,b.minZ); glVertex3f(b.maxX,y1,b.minZ);
        glVertex3f(b.maxX,y1,b.minZ); glVertex3f(b.maxX,y1,b.maxZ);
        glVertex3f(b.maxX,y1,b.maxZ); glVertex3f(b.minX,y1,b.maxZ);
        glVertex3f(b.minX,y1,b.maxZ); glVertex3f(b.minX,y1,b.minZ);
        // Four upright edges.
        glVertex3f(b.minX,y0,b.minZ); glVertex3f(b.minX,y1,b.minZ);
        glVertex3f(b.maxX,y0,b.minZ); glVertex3f(b.maxX,y1,b.minZ);
        glVertex3f(b.maxX,y0,b.maxZ); glVertex3f(b.maxX,y1,b.maxZ);
        glVertex3f(b.minX,y0,b.maxZ); glVertex3f(b.minX,y1,b.maxZ);
    }
    if(!mainDoorOpen) {
        glColor3f(1.f,.8f,.1f);
        glVertex3f(-1.35f,.07f,-8.18f); glVertex3f(1.35f,.07f,-8.18f);
        glVertex3f(1.35f,.07f,-8.18f); glVertex3f(1.35f,.07f,-7.82f);
        glVertex3f(1.35f,.07f,-7.82f); glVertex3f(-1.35f,.07f,-7.82f);
        glVertex3f(-1.35f,.07f,-7.82f); glVertex3f(-1.35f,.07f,-8.18f);
    }
    glEnd(); glLineWidth(1.f);
    if(lightingWasEnabled) glEnable(GL_LIGHTING); else glDisable(GL_LIGHTING);
    if(textureWasEnabled) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
}
static void drawGameplayHUD() {
#if ONYX_HAS_TTF
    if(!overlayFont || screen!=Screen::Playing) return;
    drawPanel(12.f,12.f,560.f,76.f,.025f,.04f,.07f);
    drawOverlayText(std::string(ptBR()?"DIA ":"DAY ")+std::to_string(dayNumber)+"  |  "+gameClockText(),22,20,{255,255,255,255});
    drawOverlayText(currentMissionText(),22,45,{255,225,130,255});
    if(settings.showPerformanceOverlay) {
        float mem=processMemoryMB();
        std::string ram=mem<0.f ? "RAM: unavailable" : "RAM: "+std::to_string((int)mem)+" MB";
        const GLubyte* gpu=glGetString(GL_RENDERER);
        std::string gpuName=gpu?reinterpret_cast<const char*>(gpu):"unknown";
        if(gpuName.size()>31) gpuName=gpuName.substr(0,31)+"...";
        drawPanel((float)width-340.f,12.f,328.f,86.f,.025f,.04f,.07f);
        drawOverlayText("FPS: "+std::to_string((int)fps), (int)width-328,20,{255,255,255,255});
        drawOverlayText(ram, (int)width-328,43,{255,255,255,255});
        drawOverlayText("GPU: "+gpuName, (int)width-328,66,{190,220,255,255});
        drawOverlayText("VRAM: shared/unknown",(int)width-328,84,{190,220,255,255});
    }
    if(debugEnabled) {
        drawPanel((float)width/2.f-190.f,12.f,380.f,52.f,.16f,.035f,.035f);
        drawOverlayText("DEBUG COLLISIONS: ON | F4 toggle | E door",(int)width/2-178,25,{255,205,180,255});
    }
#endif
}
static void drawTutorialOverlay() {
#if ONYX_HAS_TTF
    if(!overlayFont || screen!=Screen::Tutorial) return;
    drawPanel((float)width/2.f-285.f,(float)height/2.f-150.f,570.f,300.f,.035f,.055f,.09f);
    drawOverlayText(ptBR()?"TUTORIAL DO ONYX SCHOOL":"ONYX SCHOOL TUTORIAL",(int)width/2-245,(int)height/2-120,{255,255,255,255});
    const char* stepsPT[]={"1/4 - Use W A S D para andar.","2/4 - Mova o mouse para olhar ao redor.","3/4 - Pressione ESPACO para pular.","4/4 - Pressione E perto da porta para abrir."};
    const char* stepsEN[]={"1/4 - Use W A S D to move.","2/4 - Move the mouse to look around.","3/4 - Press SPACE to jump.","4/4 - Press E near the door to open it."};
    drawOverlayText(ptBR()?stepsPT[tutorialStep]:stepsEN[tutorialStep],(int)width/2-245,(int)height/2-55,{255,230,155,255});
    drawOverlayText(ptBR()?"ENTER/ESPACO: PROXIMO   H: PULAR TUTORIAL":"ENTER/SPACE: NEXT   H: SKIP TUTORIAL",(int)width/2-245,(int)height/2+55,{200,225,255,255});
#endif
}

static void drawPanel(float x,float y,float w,float h,float r,float g,float b) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity(); glDisable(GL_DEPTH_TEST);
    glColor4f(r,g,b,.94f); glBegin(GL_QUADS); glVertex2f(x,y); glVertex2f(x+w,y); glVertex2f(x+w,y+h); glVertex2f(x,y+h); glEnd();
    glEnable(GL_DEPTH_TEST); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}
static void verifyGPU() {
    gpuReport.clear();
    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* version = glGetString(GL_VERSION);
    gpuReport += "OpenGL vendor: "; gpuReport += vendor ? reinterpret_cast<const char*>(vendor) : "unknown";
    gpuReport += " | renderer: "; gpuReport += renderer ? reinterpret_cast<const char*>(renderer) : "unknown";
    gpuReport += " | version: "; gpuReport += version ? reinterpret_cast<const char*>(version) : "unknown";
    gpuReport += " | OpenGL 2.1: ";
    std::string detectedGpu = renderer ? reinterpret_cast<const char*>(renderer) : "";
    std::transform(detectedGpu.begin(), detectedGpu.end(), detectedGpu.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (detectedGpu.find("intel") != std::string::npos &&
        (detectedGpu.find("gma") != std::string::npos || detectedGpu.find("graphics media accelerator") != std::string::npos)) {
        gpuUpgradeAdvice = "LEGACY INTEL GMA DETECTED: test mode only; upgrade GPU recommended. DLSS unsupported.";
        gpuReport += " | GPU class: legacy Intel GMA; DLSS: NOT SUPPORTED; upgrade recommended";
    } else if (detectedGpu.find("geforce gtx 1080") != std::string::npos) {
        gpuUpgradeAdvice = "GTX 1080 detected: DLSS unsupported; use native rendering or FSR.";
        gpuReport += " | GPU class: GTX 1080; DLSS: NOT SUPPORTED";
    } else if (detectedGpu.find("geforce rtx 5090") != std::string::npos) {
        gpuUpgradeAdvice = "RTX 5090 detected: DLSS-capable hardware; game integration is still required.";
        gpuReport += " | GPU class: RTX 5090; DLSS hardware capable (integration required)";
    } else {
        gpuUpgradeAdvice = "GPU detected. Check driver support; DLSS requires supported RTX hardware and game integration.";
        gpuReport += " | GPU class: check vendor/model for feature support";
    }
    int major=0,minor=0;
    if (version) {
        std::sscanf(reinterpret_cast<const char*>(version), "%d.%d", &major, &minor);
    }
    gpuReport += (major > 2 || (major == 2 && minor >= 1)) ? "SUPPORTED" : "NOT CONFIRMED";
#if ONYX_HAS_VULKAN
    VkApplicationInfo app{}; app.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName="Onyx School"; app.applicationVersion=VK_MAKE_VERSION(1,0,0);
    app.pEngineName="Onyx School"; app.engineVersion=VK_MAKE_VERSION(1,0,0); app.apiVersion=VK_API_VERSION_1_2;
    VkInstanceCreateInfo ci{}; ci.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ci.pApplicationInfo=&app;
    VkInstance instance=VK_NULL_HANDLE;
    VkResult result=vkCreateInstance(&ci,nullptr,&instance);
    if (result == VK_SUCCESS) {
        uint32_t count=0; vkEnumeratePhysicalDevices(instance,&count,nullptr);
        std::string vkText=" | Vulkan loader: available; physical devices: "+std::to_string(count);
        bool supported=false;
        if (count) {
            std::vector<VkPhysicalDevice> devices(count); vkEnumeratePhysicalDevices(instance,&count,devices.data());
            for (auto d:devices) {
                VkPhysicalDeviceProperties p{}; vkGetPhysicalDeviceProperties(d,&p);
                vkText += " | "; vkText += p.deviceName;
                if (p.apiVersion >= VK_API_VERSION_1_2) supported=true;
            }
        }
        vkText += supported ? " | Vulkan 1.2+: SUPPORTED" : " | Vulkan 1.2+: NOT CONFIRMED";
        gpuReport += vkText; vkDestroyInstance(instance,nullptr);
    } else gpuReport += " | Vulkan: vkCreateInstance failed (driver/loader unavailable or incompatible)";
#else
    gpuReport += " | Vulkan: not compiled in (install libvulkan-dev and Vulkan loader/driver)";
#endif
    std::printf("GPU verification: %s\n", gpuReport.c_str());
    setTitle("GPU verification complete (details in terminal)");
}
static void showMenu() {
    if (screen == Screen::Loading) { status=tr("LOADING ONYX SCHOOL... PLEASE WAIT","CARREGANDO ONYX SCHOOL... AGUARDE"); drawPanel(width/2.f-260,80,520,480,.05f,.08f,.13f); setTitle(status); return; }
    if (screen == Screen::MainMenu) {
        status=tr("MAIN MENU: ENTER=PLAY | H=SKIP TUTORIAL | S=SETTINGS | G=VERIFY GPU | A=GRAPHICS | F3=DEBUG | M=MULTIPLAYER | Q=QUIT","MENU: ENTER=JOGAR | H=PULAR TUTORIAL | S=CONFIGURACOES | G=GPU | A=GRAFICOS | F3=DEBUG | M=MULTIJOGADOR | Q=SAIR");
    } else if (screen == Screen::Tutorial) {
        status=ptBR()?"TUTORIAL: ENTER/SPACE=PROXIMO | H=PULAR":"TUTORIAL: ENTER/SPACE=NEXT | H=SKIP";
    } else if (screen == Screen::DayEnd) {
        status=ptBR()?"FIM DO DIA: 12:00 | ENTER=PROXIMO DIA | ESC=MENU PRINCIPAL":"DAY COMPLETE: 12:00 | ENTER=NEXT DAY | ESC=MAIN MENU";
    } else if (screen == Screen::Settings) {
        status=tr("SETTINGS: 4=30 5=60 6=120 7=144 0=UNLIMITED | F=FPS | V=VSYNC | +/-=MOUSE | L=LANGUAGE | P=PERF HUD | ESC=BACK","CONFIGURACOES: 4=30 5=60 6=120 7=144 0=ILIMITADO | F=FPS | V=VSYNC | +/-=MOUSE | L=IDIOMA | P=HUD DESEMPENHO | ESC=VOLTAR"); status += std::string(" | L=") + languageName();
    } else if (screen == Screen::Graphics) {
        status=tr("GRAPHICS: A=OPENGL 2.1 | B=VULKAN CHECK ONLY | 1=LOW 2=MEDIUM 3=HIGH 4=ULTRA | ESC=BACK","GRAFICOS: A=OPENGL 2.1 | B=APENAS TESTE VULKAN | 1=BAIXO 2=MEDIO 3=ALTO 4=ULTRA | ESC=VOLTAR");
    } else if (screen == Screen::GPUInfo) {
        status=tr("GPU VERIFY: DETAILS PRINTED TO TERMINAL | ENTER/ESC=BACK","VERIFICACAO DA GPU: DETALHES NO TERMINAL | ENTER/ESC=VOLTAR");
    } else if (screen == Screen::Debug) {
        status=tr("DEBUG: 1=FPS 2=RESET 3=SAVE 4=LOAD 5=GPU 6=QUALITY 7=COLLISIONS 8=DOOR | F3/ESC=BACK",
                  "DEBUG: 1=FPS 2=RESETAR 3=SALVAR 4=CARREGAR 5=GPU 6=QUALIDADE 7=COLISOES 8=PORTA | F3/ESC=VOLTAR");
        status += " | XYZ=" + std::to_string(playerX).substr(0,5) + "," + std::to_string(1.65f+jumpHeight).substr(0,5) + "," + std::to_string(playerZ).substr(0,5);
        status += " | FPS=" + std::to_string((int)fps) + " | Q=" + qualityName();
    } else status=tr("PLAYING: WASD MOVE | MOUSE LOOK | SPACE JUMP | E INTERACT | F4 COLLISION DEBUG | F5 SAVE | F9 LOAD | ESC MENU","JOGANDO: WASD MOVER | MOUSE OLHAR | ESPACO PULAR | E INTERAGIR | F4 DEBUG COLISOES | F5 SALVAR | F9 CARREGAR | ESC MENU");
    drawPanel(width/2.f-300,80,600,screen==Screen::Debug?200:480,.05f,.08f,.13f);
#if ONYX_HAS_TTF
    if(overlayFont) {
        int x=(int)width/2-270, y=120;
        if(screen==Screen::MainMenu) {
            drawOverlayText("ONYX SCHOOL",x,y,{255,255,255,255});
            drawOverlayText(ptBR()?"ENTER  Novo jogo":"ENTER  New game",x,y+52,{255,230,160,255});
            drawOverlayText(ptBR()?"H  Pular tutorial":"H  Skip tutorial",x,y+82,{255,255,255,255});
            drawOverlayText(ptBR()?"S  Configuracoes graficas":"S  Settings",x,y+112,{255,255,255,255});
            drawOverlayText(ptBR()?"M  Multiplayer LAN":"M  LAN multiplayer",x,y+142,{255,255,255,255});
            drawOverlayText(ptBR()?"F3  Debug   |   Q  Sair":"F3  Debug   |   Q  Quit",x,y+172,{255,255,255,255});
            drawOverlayText(status,x,y+220,{170,205,255,255});
        } else if(screen==Screen::Tutorial) drawTutorialOverlay();
        else if(screen==Screen::DayEnd) {
            drawOverlayText(ptBR()?"PRIMEIRO DIA CONCLUIDO":"FIRST DAY COMPLETE",x,y,{255,255,255,255});
            drawOverlayText("06:00 -> 12:00",x,y+50,{255,225,135,255});
            drawOverlayText(ptBR()?"Salas visitadas: ":"Rooms visited: ",x,y+85,{255,255,255,255});
            drawOverlayText(std::to_string(roomsVisited)+" / 20",x,y+110,{255,225,135,255});
            drawOverlayText(ptBR()?"ENTER: avancar para o proximo dia":"ENTER: continue to the next day",x,y+160,{220,235,255,255});
        } else if(screen==Screen::Debug) {
            drawOverlayText(ptBR()?"MODO DE DEPURACAO":"DEBUG MODE",x,y,{255,255,255,255});
            drawOverlayText("FPS="+std::to_string((int)fps)+"  XYZ="+std::to_string(playerX).substr(0,5)+", "+std::to_string(playerZ).substr(0,5),x,y+35,{255,225,135,255});
            drawOverlayText("7 collision overlay: "+std::string(debugEnabled?"ON":"OFF")+" | 8 main door: "+std::string(mainDoorOpen?"OPEN":"CLOSED"),x,y+68,{255,255,255,255});
        } else if(screen==Screen::GPUInfo) {
            drawOverlayText(ptBR()?"VERIFICACAO DA GPU":"GPU VERIFICATION",x,y,{255,255,255,255});
            drawOverlayText(gpuUpgradeAdvice,x,y+42,{255,205,130,255});
            drawOverlayText(ptBR()?"Detalhes completos no terminal":"Full hardware details in terminal",x,y+82,{200,220,255,255});
            drawOverlayText(ptBR()?"ESC: voltar":"ESC: back",x,y+122,{200,220,255,255});
        } else {
            drawOverlayText(status,x,y,{255,255,255,255});
            drawOverlayText(ptBR()?"ESC: voltar":"ESC: back",x,y+40,{200,220,255,255});
        }
    }
#endif
    setTitle(status);
}
static void toggleFullscreen() {
    settings.fullscreen=!settings.fullscreen;
    SDL_SetWindowFullscreen(window, settings.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}
static void handleKey(SDL_Keycode key) {
    if (chatInputActive) {
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            sendChatMessage(chatInput); chatInput.clear(); chatInputActive = false; SDL_StopTextInput(); setTitle(status);
        } else if (key == SDLK_ESCAPE) { chatInput.clear(); chatInputActive = false; SDL_StopTextInput(); setTitle(); }
        else if (key == SDLK_BACKSPACE && !chatInput.empty()) { chatInput.pop_back(); setTitle("CHAT: "+chatInput+"_"); }
        return;
    }
    if (screen == Screen::Playing && key == SDLK_RETURN) {
        chatInput.clear(); chatInputActive = true; SDL_StartTextInput(); setTitle("CHAT: type message and press ENTER | ESC cancels"); return;
    }
    if (screen==Screen::Tutorial) {
        if(key==SDLK_h || key==SDLK_ESCAPE) { tutorialCompleted=true; saveSettings(); screen=Screen::Playing; SDL_SetRelativeMouseMode(SDL_TRUE); status=ptBR()?"Tutorial pulado":"Tutorial skipped"; }
        else if(key==SDLK_RETURN || key==SDLK_SPACE) {
            if(++tutorialStep>=4) { tutorialCompleted=true; saveSettings(); screen=Screen::Playing; SDL_SetRelativeMouseMode(SDL_TRUE); status=ptBR()?"Tutorial concluido":"Tutorial complete"; }
        }
        setTitle(status); return;
    }
    if(screen==Screen::DayEnd) {
        if(key==SDLK_RETURN) { ++dayNumber; resetDay(); screen=Screen::Playing; SDL_SetRelativeMouseMode(SDL_TRUE); status=ptBR()?"Dia iniciado":"New day started"; }
        else if(key==SDLK_ESCAPE) { screen=Screen::MainMenu; SDL_SetRelativeMouseMode(SDL_FALSE); }
        setTitle(status); return;
    }
    if(screen==Screen::Playing && key==SDLK_F4) { debugEnabled=!debugEnabled; status=std::string("Collision overlay: ")+(debugEnabled?"ON":"OFF"); setTitle(status); return; }
    if (key==SDLK_F3) {
        if (screen==Screen::Debug) { screen=debugReturnScreen; if(screen==Screen::Playing) SDL_SetRelativeMouseMode(SDL_TRUE); }
        else { debugReturnScreen=screen; screen=Screen::Debug; SDL_SetRelativeMouseMode(SDL_FALSE); }
        setTitle(); return;
    }
    if (screen==Screen::Debug) {
        switch(key) {
            case SDLK_1: settings.showFPS=!settings.showFPS; status=std::string("Debug: FPS ")+(settings.showFPS?"ON":"OFF"); break;
            case SDLK_2: playerX=0.f; playerZ=5.f; yaw=0.f; pitch=0.f; status="Debug: player position reset"; break;
            case SDLK_3: saveGame(); break;
            case SDLK_4: loadGame(); break;
            case SDLK_5: verifyGPU(); break;
            case SDLK_6: settings.quality=(settings.quality+1)%4; status=std::string("Debug: quality ")+qualityName(); break;
            case SDLK_7: debugEnabled=!debugEnabled; status=std::string("Debug collision overlay: ")+(debugEnabled?"ON":"OFF"); break;
            case SDLK_8: mainDoorOpen=!mainDoorOpen; status=std::string("Debug main door: ")+(mainDoorOpen?"OPEN":"CLOSED"); break;
            default: break;
        }
        saveSettings(); setTitle(status); return;
    }
    if (key==SDLK_F11) { toggleFullscreen(); saveSettings(); return; }
    if (key==SDLK_F5) { saveGame(); saveSettings(); setTitle(status); return; }
    if (key==SDLK_F9) { loadGame(); setTitle(status); return; }
    if (key==SDLK_t) { speak(voiceLine()); status=std::string(tr("VOICE: ","FALA: "))+voiceLine(); dialogueIndex=(dialogueIndex+1)%dialogueCount; setTitle(status); return; }
    if (screen==Screen::Playing && key==SDLK_F12) { saveScreenshot(); setTitle(status); return; }
    if (screen==Screen::Playing && key==SDLK_e) {
        if(std::hypot(playerX,playerZ+8.0f)<3.4f) {
            mainDoorOpen=!mainDoorOpen;
            status=std::string(ptBR()?"Porta principal ":"Main door ")+(mainDoorOpen?(ptBR()?"aberta":"opened"):(ptBR()?"fechada":"closed"));
            setTitle(status); return;
        }
        const float bx=gameBallX, bz=gameBallZ;
        if(std::hypot(playerX-bx,playerZ-bz)<3.0f) { float rad=yaw*3.14159265f/180.0f; gameBallVX=-std::sin(rad)*9.0f; gameBallVZ=-std::cos(rad)*9.0f; status="Kicked the ball!"; speak(ptBR()?"Vamos jogar bola!":"Let's play ball!"); }
        else {
            status=currentMissionText();
        }
        setTitle(status); return;
    }
    if (key==SDLK_ESCAPE) {
        if (screen==Screen::Playing) { screen=Screen::MainMenu; SDL_SetRelativeMouseMode(SDL_FALSE); }
        else if (screen==Screen::Settings || screen==Screen::Graphics || screen==Screen::GPUInfo || screen==Screen::Debug) screen=Screen::MainMenu;
        else running=false;
        return;
    }
    if (screen==Screen::MainMenu) {
        if (key==SDLK_RETURN) beginGame();
        else if (key==SDLK_h) { tutorialCompleted=true; saveSettings(); beginGame(); }
        else if (key==SDLK_s) screen=Screen::Settings;
        else if (key==SDLK_a) screen=Screen::Graphics;
        else if (key==SDLK_g) { verifyGPU(); screen=Screen::GPUInfo; }
        else if (key==SDLK_m) {
            if (multiplayerConnected) disconnectMultiplayer();
            else {
                std::ifstream cfg("multiplayer.txt"); std::string host="127.0.0.1"; int port=27888;
                if(cfg) { std::getline(cfg,host); cfg>>port; }
                connectMultiplayer(host, std::clamp(port,1,65535));
            }
            setTitle(status);
        }
        else if (key==SDLK_q) running=false;
        return;
    }
    if (screen==Screen::Settings) {
        switch(key) {
            case SDLK_4: settings.maxFPS=30; break;
            case SDLK_5: settings.maxFPS=60; break;
            case SDLK_6: settings.maxFPS=120; break;
            case SDLK_7: settings.maxFPS=144; break;
            case SDLK_0: settings.maxFPS=0; break;
            case SDLK_f: settings.showFPS=!settings.showFPS; break;
            case SDLK_p: settings.showPerformanceOverlay=!settings.showPerformanceOverlay; break;
            case SDLK_l: settings.language=(settings.language+1)%10; status=std::string("Language: ")+languageName(); break;
            case SDLK_v: settings.vsync=!settings.vsync; SDL_GL_SetSwapInterval(settings.vsync?1:0); break;
            case SDLK_EQUALS: case SDLK_PLUS: settings.sensitivity=std::min(1.0f,settings.sensitivity+.02f); break;
            case SDLK_MINUS: settings.sensitivity=std::max(.01f,settings.sensitivity-.02f); break;
            default: break;
        }
        saveSettings(); setTitle(std::string("Language: ")+languageName()); return;
    }
    if (screen==Screen::Graphics) {
        if (key==SDLK_a) { settings.graphicsAPI=0; setTitle("OpenGL selected; active renderer is OpenGL"); }
        else if (key==SDLK_b) { settings.graphicsAPI=1; setTitle("Vulkan selected for verification only; renderer still OpenGL"); }
        else if (key==SDLK_1) settings.quality=0;
        else if (key==SDLK_2) settings.quality=1;
        else if (key==SDLK_3) settings.quality=2;
        else if (key==SDLK_4) settings.quality=3;
        else if (key==SDLK_g) { verifyGPU(); screen=Screen::GPUInfo; }
        saveSettings(); setTitle(); return;
    }
    if (screen==Screen::GPUInfo && (key==SDLK_RETURN || key==SDLK_g)) screen=Screen::MainMenu;
}
static void updatePlayer(float dt) {
    if (screen!=Screen::Playing) return;
    float baseSpeed=keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT] ? 8.0f : 4.0f;
    float speed=baseSpeed*dt, rad=yaw*3.14159265f/180.f;
    float fx=-std::sin(rad), fz=-std::cos(rad), rx=std::cos(rad), rz=-std::sin(rad);
    float moveX=0.f, moveZ=0.f;
    if(keys[SDL_SCANCODE_W]) { moveX+=fx; moveZ+=fz; }
    if(keys[SDL_SCANCODE_S]) { moveX-=fx; moveZ-=fz; }
    if(keys[SDL_SCANCODE_A]) { moveX-=rx; moveZ-=rz; }
    if(keys[SDL_SCANCODE_D]) { moveX+=rx; moveZ+=rz; }
    if(activeController && SDL_GameControllerGetAttached(activeController)) {
        constexpr int deadzone=7000;
        int ax=SDL_GameControllerGetAxis(activeController,SDL_CONTROLLER_AXIS_LEFTX);
        int ay=SDL_GameControllerGetAxis(activeController,SDL_CONTROLLER_AXIS_LEFTY);
        if(std::abs(ax)<deadzone) ax=0; if(std::abs(ay)<deadzone) ay=0;
        float sx=(float)ax/32767.f, sy=(float)ay/32767.f;
        moveX+=rx*sx-fx*sy; moveZ+=rz*sx-fz*sy;
        int lookX=SDL_GameControllerGetAxis(activeController,SDL_CONTROLLER_AXIS_RIGHTX);
        int lookY=SDL_GameControllerGetAxis(activeController,SDL_CONTROLLER_AXIS_RIGHTY);
        if(std::abs(lookX)<deadzone) lookX=0; if(std::abs(lookY)<deadzone) lookY=0;
        yaw+=((float)lookX/32767.f)*125.f*dt;
        pitch=std::clamp(pitch+((float)lookY/32767.f)*100.f*dt,-85.f,85.f);
        if(SDL_GameControllerGetButton(activeController,SDL_CONTROLLER_BUTTON_LEFTSTICK)) baseSpeed=8.f;
        speed=baseSpeed*dt;
    }
    float magnitude=std::hypot(moveX,moveZ);
    if(magnitude>0.001f) { moveX=moveX/magnitude*speed; moveZ=moveZ/magnitude*speed; }
    // Axis-separated, swept-small-step collision prevents tunnelling through walls/desks at low FPS.
    int steps=std::max(1,(int)std::ceil(std::max(std::abs(moveX),std::abs(moveZ))/.08f));
    float sx=moveX/steps, sz=moveZ/steps;
    for(int i=0;i<steps;i++) {
        if(!isBlockedAt(playerX+sx,playerZ)) playerX+=sx;
        if(!isBlockedAt(playerX,playerZ+sz)) playerZ+=sz;
    }
    constexpr float gravity=15.0f;
    if (!onGround) { jumpVelocity-=gravity*dt; jumpHeight+=jumpVelocity*dt; if (jumpHeight<=0.0f) { jumpHeight=0.0f; jumpVelocity=0.0f; onGround=true; } }
    dayElapsedSeconds+=dt; // accelerated school clock: 1 real second = 1 in-game minute
    updateMissions();
    if(dayElapsedSeconds>=360.f && !dayEndShown) {
        dayElapsedSeconds=360.f; dayEndShown=true; screen=Screen::DayEnd; SDL_SetRelativeMouseMode(SDL_FALSE); status=ptBR()?"Fim do dia: 12:00":"Day complete: 12:00";
    }
}
static void countFPS() {
    Uint64 now=SDL_GetTicks64(); ++fpsFrames;
    if (!fpsLastTime) fpsLastTime=now;
    Uint64 elapsed=now-fpsLastTime;
    if(elapsed>=1000) { fps=fpsFrames*1000.f/static_cast<float>(elapsed); fpsFrames=0; fpsLastTime=now; if(settings.showFPS && !chatInputActive) setTitle(); }
}
int main(int argc, char** argv) {
    loadSettings();
    // Optional direct connection: ./OnyxSchool3D --connect 192.168.1.20 --port 27888
    bool autoConnect=false, customName=false;
    for(int i=1;i<argc;i++) {
        if(std::strcmp(argv[i],"--connect")==0 && i+1<argc) { serverHost=argv[++i]; autoConnect=true; }
        else if(std::strcmp(argv[i],"--port")==0 && i+1<argc) { try { serverPort=std::clamp(std::stoi(argv[++i]),1,65535); } catch(...) {} }
        else if(std::strcmp(argv[i],"--name")==0 && i+1<argc) { playerName=argv[++i]; customName=true; }
    }
    if(!customName) playerName="Student"+std::to_string(static_cast<long long>(onyxProcessId()));
    if(autoConnect) connectMultiplayer(serverHost,serverPort);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS|SDL_INIT_GAMECONTROLLER)!=0) { std::fprintf(stderr,"SDL_Init failed: %s\n",SDL_GetError()); return 1; }
    for(int i=0;i<SDL_NumJoysticks() && !activeController;i++) openGameController(i);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    window=SDL_CreateWindow("Onyx School",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE);
    if(!window) { std::fprintf(stderr,"Window creation failed: %s\n",SDL_GetError()); SDL_Quit(); return 1; }
    glContext=SDL_GL_CreateContext(window);
    if(!glContext) { std::fprintf(stderr,"OpenGL context failed: %s\n",SDL_GetError()); SDL_DestroyWindow(window); SDL_Quit(); return 1; }
#if ONYX_HAS_TTF
    if(TTF_Init()==0) {
#ifdef _WIN32
        const char* fonts[] = {"C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/tahoma.ttf", nullptr};
#else
        const char* fonts[] = {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf", "/usr/share/fonts/truetype/freefont/FreeSans.ttf", nullptr};
#endif
        for(int i=0;fonts[i] && !overlayFont;i++) overlayFont=TTF_OpenFont(fonts[i],16);
        if(!overlayFont) std::fprintf(stderr,"[Onyx] SDL_ttf initialized but no supported system font found; chat text overlay disabled.\\n");
    } else std::fprintf(stderr,"[Onyx] SDL_ttf unavailable; chat still works via window title.\\n");
#endif
    SDL_GL_SetSwapInterval(settings.vsync?1:0); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); resizeGL(width,height);
    if(settings.fullscreen) SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    loadingStarted=SDL_GetTicks64();
    Uint64 previous=SDL_GetPerformanceCounter(); const double freq=static_cast<double>(SDL_GetPerformanceFrequency());
    while(running) {
        Uint64 frameStart=SDL_GetPerformanceCounter(); SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT) running=false;
            else if(event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_SIZE_CHANGED) resizeGL(event.window.data1,event.window.data2);
            else if(event.type==SDL_CONTROLLERDEVICEADDED) openGameController(event.cdevice.which);
            else if(event.type==SDL_CONTROLLERDEVICEREMOVED) closeGameControllerIfInstance(event.cdevice.which);
            else if(event.type==SDL_CONTROLLERBUTTONDOWN && activeController) {
                if(event.cbutton.button==SDL_CONTROLLER_BUTTON_A && screen==Screen::Playing && onGround) { jumpVelocity=6.2f; onGround=false; }
                else if(event.cbutton.button==SDL_CONTROLLER_BUTTON_X && screen==Screen::Playing) handleKey(SDLK_e);
                else if(event.cbutton.button==SDL_CONTROLLER_BUTTON_START) handleKey(SDLK_ESCAPE);
                else if(event.cbutton.button==SDL_CONTROLLER_BUTTON_BACK) handleKey(SDLK_F3);
            }
            else if(event.type==SDL_TEXTINPUT && chatInputActive) {
                if (chatInput.size() < 180) { chatInput += event.text.text; setTitle("CHAT: "+chatInput+"_"); }
            }
            else if(event.type==SDL_KEYDOWN) { if(!event.key.repeat) { handleKey(event.key.keysym.sym); if(!chatInputActive && event.key.keysym.scancode==SDL_SCANCODE_SPACE && screen==Screen::Playing && onGround) { jumpVelocity=6.2f; onGround=false; } } if(!chatInputActive && event.key.keysym.scancode<SDL_NUM_SCANCODES) keys[event.key.keysym.scancode]=true; }
            else if(event.type==SDL_KEYUP) { if(event.key.keysym.scancode<SDL_NUM_SCANCODES) keys[event.key.keysym.scancode]=false; }
            else if(event.type==SDL_MOUSEMOTION && screen==Screen::Playing) { yaw+=event.motion.xrel*settings.sensitivity; pitch=std::clamp(pitch+event.motion.yrel*settings.sensitivity,-85.f,85.f); }
        }
        Uint64 current=SDL_GetPerformanceCounter(); float dt=static_cast<float>((current-previous)/freq); previous=current; dt=std::min(dt,.05f);
        if(screen==Screen::Loading && SDL_GetTicks64()-loadingStarted>1400) screen=Screen::MainMenu;
        updatePlayer(dt); networkTick(); drawSchoolCampus();
        if(screen==Screen::Playing) drawGameplayHUD();
        if(screen!=Screen::Playing) showMenu();
        drawChatOverlay();
        SDL_GL_SwapWindow(window); countFPS();
        if(!settings.vsync && settings.maxFPS>0) {
            double target=1.0/settings.maxFPS;
            double elapsed=(SDL_GetPerformanceCounter()-frameStart)/freq;
            if(elapsed<target) { double remaining=target-elapsed; if(remaining>.002) SDL_Delay(static_cast<Uint32>((remaining-.001)*1000.0)); }
        }
    }
    if(chatInputActive) SDL_StopTextInput(); if(multiplayerConnected) disconnectMultiplayer(); stopNetworkRuntime(); saveSettings();
#if ONYX_HAS_TTF
    clearOverlayTextCache();
    if(overlayFont) TTF_CloseFont(overlayFont); TTF_Quit();
#endif
    if(activeController) { SDL_GameControllerClose(activeController); activeController=nullptr; }
    SDL_GL_DeleteContext(glContext); SDL_DestroyWindow(window); SDL_Quit(); return 0;
}
