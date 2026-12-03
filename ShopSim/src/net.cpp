// ShopSim - шаг 5.56: сеть (UDP). См. net.h. raylib.h сюда не включается.
#include "net.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <string>
#include <algorithm>
#include <chrono>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  define NOGDI
#  define NOUSER
#  include <winsock2.h>
#  include <ws2tcpip.h>
typedef SOCKET sock_t;
typedef int socklen_tt;
#  define BADSOCK INVALID_SOCKET
static void closeSock(sock_t s) { closesocket(s); }
static bool wouldBlock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
#else
#  include <sys/types.h>
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <unistd.h>
#  include <cerrno>
typedef int sock_t;
typedef socklen_t socklen_tt;
#  define BADSOCK (-1)
static void closeSock(sock_t s) { close(s); }
static bool wouldBlock() { return errno == EWOULDBLOCK || errno == EAGAIN; }
#endif

namespace net {
namespace {

sock_t gSock = BADSOCK;
int gPort = PORT;
uint32_t gId = 0, gSeq = 0;
std::string gName, gErr, gLocal;
struct Addr { uint32_t ip = 0; uint16_t port = 0; double seen = 0; bool manual = false; };   // ip и port - в сетевом порядке байт
std::vector<Addr> gPeers;              // адреса, откуда уже приходили пакеты, и заданные вручную: им шлём ещё и напрямую
uint32_t gBcast = 0;                   // широковещательный адрес своей подсети (считаем её /24)
long long gSent = 0, gRecv = 0, gBad = 0, gOwn = 0;
bool gWsa = false;
#pragma pack(push, 1)
struct BlobHdr { uint32_t magic, from, to, key, msg, total; uint16_t part, parts, len; uint8_t type, pad; };
#pragma pack(pop)
struct Asm { uint32_t from = 0, msg = 0, to = 0, key = 0, total = 0; uint8_t type = 0; int parts = 0, have = 0; double t = 0; std::vector<std::string> chunk; std::vector<char> got; };
std::vector<Asm> gAsm;                 // посылки, которые ещё собираются
std::vector<Blob> gBlobs;              // собранные, ждут pollBlob
std::vector<uint64_t> gDone;           // (от кого, номер) уже собранных: одна рассылка приходит по нескольку раз
uint32_t gMsg = 0;
long long gBlobIn = 0, gBlobOut = 0;
const int CHUNK = 1100;

bool platformInit() {
#if defined(_WIN32)
    if (!gWsa) { WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return false; gWsa = true; }
#endif
    return true;
}
void nonBlocking(sock_t s) {
#if defined(_WIN32)
    u_long on = 1; ioctlsocket(s, FIONBIO, &on);
#else
    int fl = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, fl | O_NONBLOCK);
#endif
}
sock_t openSock(int port, bool reuse) {
    sock_t s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == BADSOCK) return BADSOCK;
    int on = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&on, sizeof on);
    if (reuse) {
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&on, sizeof on);
#if defined(SO_REUSEPORT) && !defined(_WIN32)
        setsockopt(s, SOL_SOCKET, SO_REUSEPORT, (const char*)&on, sizeof on);      // две игры на одной машине (для проверки)
#endif
    }
    sockaddr_in a; std::memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons((uint16_t)port);
    if (bind(s, (sockaddr*)&a, sizeof a) != 0) { closeSock(s); return BADSOCK; }
    nonBlocking(s);
    return s;
}
// свой адрес в сети: «соединяем» UDP-сокет с внешним адресом (пакеты при этом не уходят) и смотрим, какой адрес выбрала система
uint32_t findLocalIp() {
    sock_t s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == BADSOCK) return 0;
    uint32_t ip = 0;
    for (const char* probe : {"192.168.255.254", "10.255.255.254", "8.8.8.8"}) {
        sockaddr_in a; std::memset(&a, 0, sizeof a);
        a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = inet_addr(probe);
        if (connect(s, (sockaddr*)&a, sizeof a) != 0) continue;
        sockaddr_in me; socklen_tt ml = sizeof me;
        if (getsockname(s, (sockaddr*)&me, &ml) != 0) continue;
        const uint32_t h = ntohl(me.sin_addr.s_addr);
        if (h == 0 || (h >> 24) == 127) continue;
        ip = me.sin_addr.s_addr;
        const bool lan = (h >> 24) == 10 || (h >> 16) == 0xC0A8 || ((h >> 20) == 0xAC1);      // 10/8, 192.168/16, 172.16/12
        if (lan) break;
    }
    closeSock(s);
    return ip;
}
void sendTo(uint32_t ip, uint16_t port, const void* data, int n) {
    sockaddr_in a; std::memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = ip; a.sin_port = port;
    sendto(gSock, (const char*)data, n, 0, (sockaddr*)&a, sizeof a);
}
double nowSec() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

}  // namespace

bool start(const std::string& name, int port) {
    stop();
    gErr.clear();
    if (!platformInit()) { gErr = "сеть недоступна (WSAStartup)"; return false; }
    gPort = port > 0 ? port : PORT;
    gSock = openSock(gPort, true);
    if (gSock == BADSOCK) { gErr = "порт занят или сеть запрещена"; return false; }
    gName = name;
    if (!gId) {
        srand((unsigned)time(nullptr) ^ (unsigned)clock() ^ (unsigned)(size_t)&gId);
        gId = ((uint32_t)rand() << 16) ^ (uint32_t)rand() ^ ((uint32_t)time(nullptr) * 2654435761u);
        if (gId == 0) gId = 1;
    }
    const uint32_t ip = findLocalIp();
    gBcast = 0; gLocal.clear();
    if (ip) {
        in_addr ia; ia.s_addr = ip; gLocal = inet_ntoa(ia);
        gBcast = htonl((ntohl(ip) & 0xFFFFFF00u) | 0xFFu);
    }
    gSent = gRecv = gBad = gOwn = 0;
    gAsm.clear(); gBlobs.clear(); gDone.clear();
    return true;
}

void stop() {
    if (gSock != BADSOCK) closeSock(gSock);
    gSock = BADSOCK;
    gPeers.erase(std::remove_if(gPeers.begin(), gPeers.end(), [](const Addr& a) { return !a.manual; }), gPeers.end());
}

bool active() { return gSock != BADSOCK; }
void setName(const std::string& name) { gName = name; }

void sendBlob(uint8_t type, uint32_t to, uint32_t key, const std::string& data) {
    if (gSock == BADSOCK || data.size() > 60000) return;
    const int parts = std::max(1, (int)((data.size() + CHUNK - 1) / CHUNK));
    const uint32_t msg = ++gMsg;
    const uint16_t port = htons((uint16_t)gPort);
    const double t = nowSec();
    char buf[sizeof(BlobHdr) + CHUNK];
    for (int i = 0; i < parts; i++) {
        const int off = i * CHUNK, len = std::min(CHUNK, (int)data.size() - off);
        BlobHdr h; h.magic = MAGIC2; h.from = gId; h.to = to; h.key = key; h.msg = msg; h.total = (uint32_t)data.size();
        h.part = (uint16_t)i; h.parts = (uint16_t)parts; h.len = (uint16_t)std::max(0, len); h.type = type; h.pad = 0;
        std::memcpy(buf, &h, sizeof h);
        if (len > 0) std::memcpy(buf + sizeof h, data.data() + off, (size_t)len);
        const int n = (int)sizeof h + std::max(0, len);
        sendTo(htonl(INADDR_BROADCAST), port, buf, n);
        if (gBcast) sendTo(gBcast, port, buf, n);
        for (const Addr& a : gPeers) if (a.manual || t - a.seen < 10.0) sendTo(a.ip, a.port, buf, n);
    }
    gBlobOut++;
}
static void blobPart(const char* buf, int got) {
    BlobHdr h; std::memcpy(&h, buf, sizeof h);
    if (h.from == gId || h.from == 0) return;                             // своя рассылка
    if (h.to != 0 && h.to != gId) return;                                 // не нам
    if (h.parts == 0 || h.parts > 64 || h.part >= h.parts || h.len > CHUNK || (int)sizeof h + h.len != got || h.total > 60000) { gBad++; return; }
    const uint64_t id = ((uint64_t)h.from << 32) | h.msg;
    for (uint64_t d : gDone) if (d == id) return;
    const double t = nowSec();
    gAsm.erase(std::remove_if(gAsm.begin(), gAsm.end(), [&](const Asm& a) { return t - a.t > 6.0; }), gAsm.end());
    Asm* a = nullptr;
    for (Asm& q : gAsm) if (q.from == h.from && q.msg == h.msg) a = &q;
    if (!a) {
        if (gAsm.size() >= 48) return;
        gAsm.push_back(Asm{}); a = &gAsm.back();
        a->from = h.from; a->msg = h.msg; a->to = h.to; a->key = h.key; a->total = h.total; a->type = h.type; a->parts = h.parts;
        a->chunk.resize(h.parts); a->got.assign(h.parts, 0);
    }
    if (a->parts != h.parts || a->got[h.part]) return;
    a->chunk[h.part].assign(buf + sizeof h, h.len); a->got[h.part] = 1; a->have++; a->t = t;
    if (a->have < a->parts) return;
    Blob b; b.from = a->from; b.to = a->to; b.key = a->key; b.type = a->type;
    for (const std::string& c : a->chunk) b.data += c;
    const bool good = b.data.size() == a->total;
    gAsm.erase(gAsm.begin() + (a - gAsm.data()));
    if (!good) { gBad++; return; }
    gDone.push_back(id); if (gDone.size() > 256) gDone.erase(gDone.begin(), gDone.begin() + 128);
    if (gBlobs.size() < 256) gBlobs.push_back(std::move(b));
    gBlobIn++;
}
int pollBlob(Blob* out, int max) {
    int n = 0;
    while (n < max && !gBlobs.empty()) { out[n++] = std::move(gBlobs.front()); gBlobs.erase(gBlobs.begin()); }
    return n;
}
uint32_t myId() { return gId; }
std::string error() { return gErr; }
std::string localIp() { return gLocal; }

void addPeer(const std::string& ipPort) {
    platformInit();
    std::string ip = ipPort; int port = PORT;
    const size_t c = ipPort.find(':');
    if (c != std::string::npos) { ip = ipPort.substr(0, c); port = atoi(ipPort.c_str() + c + 1); }
    Addr a; a.ip = inet_addr(ip.c_str()); a.port = htons((uint16_t)port); a.manual = true;
    if (a.ip == 0xFFFFFFFFu || a.ip == 0) return;
    for (const Addr& o : gPeers) if (o.ip == a.ip && o.port == a.port) return;
    gPeers.push_back(a);
}

void send(Packet& p) {
    if (gSock == BADSOCK) return;
    p.magic = MAGIC; p.ver = VERSION; p.size = (uint16_t)sizeof(Packet); p.id = gId; p.seq = ++gSeq;
    std::memset(p.name, 0, sizeof p.name);
    std::strncpy(p.name, gName.c_str(), sizeof p.name - 1);
    const uint16_t port = htons((uint16_t)gPort);
    sendTo(htonl(INADDR_BROADCAST), port, &p, sizeof p);                 // всем в сети
    if (gBcast) sendTo(gBcast, port, &p, sizeof p);                      // и на адрес своей подсети: часть роутеров 255.255.255.255 не пропускает
    const double t = nowSec();
    for (const Addr& a : gPeers) if (a.manual || t - a.seen < 10.0) sendTo(a.ip, a.port, &p, sizeof p);      // тем, кого уже слышали, - напрямую
    gSent++;
}

int poll(Packet* out, int max) {
    if (gSock == BADSOCK) return 0;
    int n = 0;
    for (int guard = 0; guard < 400; guard++) {
        char buf[1500];
        sockaddr_in from; socklen_tt fl = sizeof from;
        const int got = (int)recvfrom(gSock, buf, sizeof buf, 0, (sockaddr*)&from, &fl);
        if (got < 0) { if (!wouldBlock()) gBad++; break; }
        Packet p;
        if (got >= (int)sizeof(BlobHdr)) {                                // шаг 5.57: кусок посылки
            uint32_t mg; std::memcpy(&mg, buf, 4);
            if (mg == MAGIC2) { blobPart(buf, got); continue; }
        }
        if (got != (int)sizeof(Packet)) { gBad++; continue; }
        std::memcpy(&p, buf, sizeof p);
        if (p.magic != MAGIC || p.ver != VERSION || p.size != sizeof(Packet)) { gBad++; continue; }
        if (p.id == gId) { gOwn++; continue; }                            // своя же рассылка
        p.name[sizeof p.name - 1] = 0; p.cmodel[sizeof p.cmodel - 1] = 0;
        bool known = false;
        const double t = nowSec();
        for (Addr& a : gPeers) if (a.ip == from.sin_addr.s_addr && a.port == from.sin_port) { a.seen = t; known = true; }
        if (!known && gPeers.size() < 64) { Addr a; a.ip = from.sin_addr.s_addr; a.port = from.sin_port; a.seen = t; gPeers.push_back(a); }
        gRecv++;
        if (n < max) out[n++] = p;
    }
    return n;
}

std::string info() {
    char b[256];
    snprintf(b, sizeof b, "net %s port=%d ip=%s id=%08x sent=%lld recv=%lld own=%lld bad=%lld addrs=%d", active() ? "on" : "off", gPort, gLocal.empty() ? "?" : gLocal.c_str(),
             (unsigned)gId, gSent, gRecv, gOwn, gBad, (int)gPeers.size());
    return b;
}

// два сокета на одной машине: игра (порт PORT + 11) и «другой игрок» (PORT + 12), пакеты ходят в обе стороны по 127.0.0.1
bool selfTest() {
    const int pa = PORT + 11, pb = PORT + 12;
    if (!start("Тест", pa)) { printf("NETTEST start failed: %s\n", gErr.c_str()); return false; }
    sock_t other = openSock(pb, false);
    if (other == BADSOCK) { printf("NETTEST second socket failed\n"); stop(); return false; }
    char ab[32]; snprintf(ab, sizeof ab, "127.0.0.1:%d", pb);
    addPeer(ab);
    int bad = 0, got = 0, back = 0;
    // 1. игра -> другой
    Packet me; me.x = 12.5f; me.z = -7.25f; me.zone = Z_SHOP; me.place = 40; me.veh = V_BUS;
    for (int i = 0; i < 3; i++) send(me);
    for (int tries = 0; tries < 200 && got < 3; tries++) {
        char buf[600]; sockaddr_in from; socklen_tt fl = sizeof from;
        const int n = (int)recvfrom(other, buf, sizeof buf, 0, (sockaddr*)&from, &fl);
        if (n == (int)sizeof(Packet)) {
            Packet p; std::memcpy(&p, buf, sizeof p);
            if (p.magic != MAGIC || p.id != gId || p.x != 12.5f || p.z != -7.25f || p.place != 40 || p.zone != Z_SHOP || p.veh != V_BUS || std::strcmp(p.name, "Тест") != 0) bad++;
            got++;
        } else {
#if defined(_WIN32)
            Sleep(2);
#else
            usleep(2000);
#endif
        }
    }
    // 2. другой -> игра: хороший пакет, пакет с чужой меткой, обрезанный пакет и пакет «от себя»
    Packet o; o.id = gId ^ 0x5A5A5A5Au; o.seq = 1; o.size = sizeof(Packet); o.x = 3.0f; o.y = 1.0f; o.z = 4.0f; o.carOn = 1;
    std::strncpy(o.name, "Сосед", sizeof o.name - 1); std::strncpy(o.cmodel, "v_hatch80@white", sizeof o.cmodel - 1);
    sockaddr_in to; std::memset(&to, 0, sizeof to);
    to.sin_family = AF_INET; to.sin_addr.s_addr = inet_addr("127.0.0.1"); to.sin_port = htons((uint16_t)pa);
    sendto(other, (const char*)&o, sizeof o, 0, (sockaddr*)&to, sizeof to);
    Packet wrong = o; wrong.magic = 0x12345678; sendto(other, (const char*)&wrong, sizeof wrong, 0, (sockaddr*)&to, sizeof to);
    sendto(other, (const char*)&o, 40, 0, (sockaddr*)&to, sizeof to);
    Packet self = o; self.id = gId; sendto(other, (const char*)&self, sizeof self, 0, (sockaddr*)&to, sizeof to);
    Packet in[8];
    for (int tries = 0; tries < 200 && (back < 1 || gBad < 2 || gOwn < 1); tries++) {
        const int n = poll(in, 8);
        for (int i = 0; i < n; i++) {
            if (in[i].id != o.id || in[i].x != 3.0f || in[i].z != 4.0f || !in[i].carOn || std::strcmp(in[i].name, "Сосед") != 0 || std::strcmp(in[i].cmodel, "v_hatch80@white") != 0) bad++;
            back++;
        }
#if defined(_WIN32)
        Sleep(2);
#else
        usleep(2000);
#endif
    }
    const bool ok = got == 3 && back == 1 && bad == 0 && gBad == 2 && gOwn >= 1;      // own: пакет «от себя» и эхо собственной рассылки
    printf("NETTEST packet=%d bytes out=%d/3 in=%d/1 rejected=%lld/2 own=%lld (>=1) bad=%d ip=%s %s\n", (int)sizeof(Packet), got, back, gBad, gOwn, bad, gLocal.empty() ? "?" : gLocal.c_str(), ok ? "PASS" : "FAIL");
    closeSock(other);
    stop();
    gPeers.clear();
    return ok;
}

}  // namespace net
