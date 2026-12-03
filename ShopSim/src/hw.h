// ShopSim, шаг 5.68. Что за компьютер: видеокарта, память, ядра - чтобы на слабом ПК (встроенная графика Intel HD / UHD)
// игра сама включала лёгкий режим. Файл нарочно не включает raylib.h: на Windows здесь нужен windows.h.
#pragma once
#include <string>

namespace hw {

struct Info {
    std::string gpu;      // названия видеоадаптеров через «; » (Windows: до создания окна; на других системах пусто)
    int ramMB = 0;        // вся оперативная память, МБ (0 - не узнали)
    int cores = 0;        // логических ядер
};
Info probe();
// 0 - слабая встроенная (Intel HD / UHD Graphics, старые Radeon R2-R7 / HD), 1 - средняя или неизвестная, 2 - дискретная
int gpuClass(const std::string& name);
// несколько адаптеров через «; »: слабый ПК, если есть слабая графика и нет дискретной
bool weakList(const std::string& names);
bool selfTest();
// файл save/gpu.txt: название видеокарты, которой на самом деле рисовала игра в прошлый запуск (надёжнее списка адаптеров)
std::string lastGpu(const std::string& appDir);

}
