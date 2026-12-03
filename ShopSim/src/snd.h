// ShopSim - шаг 5.16: звук. Всё синтезируется при запуске (файлов нет): сканер кассы, касса, монеты и музыка уличных музыкантов.
#pragma once
namespace snd {
// первые пять есть и в синтезе (запасной вариант), остальные - только записи из assets/sound (шаг 5.18)
enum { BEEP = 0, CASH, COIN, WRONG, BARK, STEP_A, STEP_S, STEP_W, THUNDER, HORN, CARDOOR, DOOR_OPEN, DOOR_CLOSE, ENGINE_START, NSFX };
enum { L_RAIN = 0, L_WIND, L_CITY, L_BIRDS, L_ROOM, L_ENGINE, L_SIREN, L_LIFT, L_JET, L_SEA, NLOOP };
enum { M_GUITAR_VOICE = 0, M_ACCORDION, M_GUITAR, NMUSIC };
void init(const char* assets = "assets/");     // шаг 5.17: assets/music/*.ogg - настоящие записи (CC0); нет файла - играет синтез
void close();
void setVolume(float v);                        // общая громкость 0..1
void play(int id, float vol = 1.0f);
// музыка музыканта рядом: вызывать каждый кадр; kind < 0 - никого не слышно (затихает)
void music(int kind, float vol, float pan, int variant = 0);     // variant - какая из мелодий этого инструмента
// шаг 5.18: радио в магазине и музыка в меню - вызвать ПЕРЕД music() в том же кадре; играет, когда музыканта не слышно
void radio(float vol, int track);
// фоновая петля: вызывать каждый кадр с нужной громкостью (0 - затихает и останавливается)
void loop(int id, float vol, float pitch = 1.0f, float pan = 0.5f);
int files();                                    // сколько звуков загружено из файлов
int tracks();                                   // сколько записей загружено
int checkFiles(const char* assets);               // автотест: сколько звуков из assets/sound раскодировалось
int checkTracks(const char* assets);              // автотест: сколько записей раскодировалось
bool dump(const char* dir);                     // автотест: записать всё в WAV
}
