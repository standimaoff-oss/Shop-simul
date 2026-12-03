// ShopSim - шаг 5.56: игра по локальной сети. Сервера нет: каждая игра 15 раз в секунду рассылает по сети (UDP,
// широковещательно) короткий пакет «где я и на чём еду» и слушает такие же пакеты от других. Город у всех одинаковый
// (он строится из одних и тех же данных), поэтому достаточно координат.
// Этот файл нарочно не включает raylib.h: на Windows winsock2.h и raylib.h вместе не собираются (одинаковые имена).
#pragma once
#include <cstdint>
#include <string>

namespace net {

const int PORT = 47856;
const uint32_t MAGIC = 0x314D5353;      // "SSM1"
const uint16_t VERSION = 1;

enum Zone : uint8_t { Z_STREET = 0, Z_SHOP = 1, Z_HALL = 2, Z_BANK = 3, Z_AIR = 4 };
// на чём игрок: V_CAR - за рулём своей машины, V_BUS - в автобусе (host - кто ведёт этот автобус в сети),
// V_PAX - пассажир в машине игрока host, V_JET - летит самолётом (place - рейс), V_RIDE - прокат (остров, велосипед и т. п.)
enum Veh : uint8_t { V_NONE = 0, V_CAR = 1, V_BUS = 2, V_PAX = 3, V_JET = 4, V_RIDE = 5 };

#pragma pack(push, 1)
struct Packet {
    uint32_t magic = MAGIC;
    uint16_t ver = VERSION, size = 0;
    uint32_t id = 0, seq = 0;
    char name[24] = {};
    float x = 0, y = 0, z = 0, yaw = 0;       // ноги игрока и куда он смотрит (как у моделей людей: угол от +z к +x)
    float speed = 0;                           // м/с - для походки
    uint8_t zone = 0, veh = 0, sit = 0, flags = 0;      // flags: 1 - двери автобуса открыты, 2 - фары
    int32_t place = -1;                        // помещение: номер торговой точки, подъезда или дома; для самолёта - рейс
    uint32_t look = 1;                         // внешность
    uint32_t host = 0;                         // чей транспорт (V_BUS, V_PAX)
    float lx = 0, ly = 0, lz = 0;              // место в автобусе: вправо от оси, пол, вперёд
    uint8_t carOn = 0, busOn = 0, pad0 = 0, pad1 = 0;   // я показываю свою машину / веду автобус, в котором кто-то едет
    float cx = 0, cz = 0, cyaw = 0, cv = 0;    // машина игрока
    char cmodel[24] = {};
    float bx = 0, bz = 0, byaw = 0, bv = 0;    // автобус
    float clockMin = 0;                        // время суток и погода: их задаёт игрок с наименьшим id
    int32_t day = 1;
    uint8_t weather = 0, season = 0, pad2 = 0, pad3 = 0;
};
#pragma pack(pop)

// шаг 5.57: второй вид сообщений - «посылка» произвольной длины (до 60 КБ): как выглядит магазин или квартира игрока,
// список его машин, перевод денег. Режется на куски по 1100 байт; собирается у получателя. to = 0 - всем.
const uint32_t MAGIC2 = 0x324D5353;     // "SSM2"
enum BlobType : uint8_t { B_CARS = 1, B_LOT = 2, B_HOME = 3, B_PAY = 4, B_ACK = 5, B_LOTFREE = 6, B_HOMEFREE = 7, B_VOICE = 8 };      // шаг 5.58: B_VOICE - 40 мс голоса (voice.h)
struct Blob { uint32_t from = 0, to = 0, key = 0; uint8_t type = 0; std::string data; };
void sendBlob(uint8_t type, uint32_t to, uint32_t key, const std::string& data);
int pollBlob(Blob* out, int max);                          // собранные посылки (poll() должен вызываться раньше: сокет читает он)
void setName(const std::string& name);                     // сменить имя без перезапуска сети

bool start(const std::string& name, int port = PORT);      // открыть сеть; false - не вышло (см. error())
void stop();
bool active();
uint32_t myId();
void addPeer(const std::string& ipPort);                   // адрес, куда слать напрямую ("192.168.1.5" или "127.0.0.1:47857")
void send(Packet& p);                                      // id, seq, size, magic проставляются здесь
int poll(Packet* out, int max);                            // чужие пакеты, пришедшие с прошлого раза
std::string info();                                        // строка для диагностики
std::string error();
std::string localIp();                                     // адрес этой машины в локальной сети ("" - не узнали)
bool selfTest();                                           // --nettest: два сокета на этой машине обмениваются пакетами

}
