# Быстрый старт: DPM DataMatrix Reader

## Сборка

```bash
cd c:\Projects\CPP\zxing-cpp
mkdir build && cd build

# Конфигурация с vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake

# Сборка
cmake --build . --config Release
```

## Запуск

### С камеры
```bash
# Перейдите в директорию с примерами
cd c:\Projects\CPP\zxing-cpp\build\example

# Запуск с DPM-предобработкой (по умолчанию)
Release\ZXingOpenCVDPM.exe

# Запуск без предобработки (оригинальный режим)
Release\ZXingOpenCVDPM.exe -none

# Режим 14x14 (оптимизирован для вашего случая)
Release\ZXingOpenCVDPM.exe -dpm14x14

# Режим отладки (показывает этапы обработки)
Release\ZXingOpenCVDPM.exe -debug
```

### С изображения
```bash
Release\ZXingOpenCVDPM.exe -dpm14x14 -img path\to\metal_part.png -out result.png
```

### С видео
```bash
Release\ZXingOpenCVDPM.exe -dpm -video path\to\recording.mp4
```

## Настройка параметров

### Если много бликов
```bash
-morph 5 -highlight 220 -adaptive 21
```

### Если код не детектируется
```bash
-tryHarder -morph 3 -adaptive 15
```

### Для чистых изображений
```bash
-none  # или используйте оригинальный ZXingOpenCV
```

## Примеры команд

```bash
# Базовое использование с камеры
Release\ZXingOpenCVDPM.exe -dpm14x14

# Обработка изображения с сохранением
Release\ZXingOpenCVDPM.exe -dpm -img test.png -out output.png

# Отладка - визуализация этапов
Release\ZXingOpenCVDPM.exe -debug -img test.png

# Тщательный поиск для сложных случаев
Release\ZXingOpenCVDPM.exe -dpm14x14 -tryHarder -morph 5

# Настройка под конкретную поверхность
Release\ZXingOpenCVDPM.exe -dpm -morph 7 -adaptive 25 -highlight 200
```

## Структура файлов

```
example/
├── ZXingOpenCVDPM.cpp       # Основная программа
├── DPMPreprocessing.h       # Функции предобработки
├── DPMUtils.h               # Утилиты (калибровка, статистика)
├── ZXingOpenCV.cpp/h        # Оригинальная версия
├── README_DPM.md            # Полная документация
└── QUICKSTART_DPM.md        # Этот файл
```

## Решение проблем

| Проблема | Решение |
|----------|---------|
| Не детектируется код | `-tryHarder -dpm14x14 -morph 5` |
| Много ложных срабатываний | `-highlight 220 -morph 3` |
| Медленная работа | Убрать `-tryHarder`, использовать `-dpm14x14` |
| Блики мешают | Увеличить `-highlight` до 240-250 |

## Тестирование

Проверка на синтетическом изображении:
```bash
# Создаст synthetic_datamatrix.png и попробует декодировать
# (требуется написать простой тестовый код)
```

## API для разработчиков

```cpp
#include "DPMPreprocessing.h"
#include "ZXingOpenCV.h"

cv::Mat image = cv::imread("metal.png");

// Предобработка
DPM::PreprocessingParams params;
params.morphKernelSize = 5;
cv::Mat binary = DPM::PreprocessDPM(image, params);

// Декодирование
ZXing::ImageView view(binary.data, binary.cols, binary.rows, 
                      ZXing::ImageFormat::Lum);
auto codes = ZXing::ReadBarcodes(view);
```

## Дополнительные команды

```bash
# Показать справку
Release\ZXingOpenCVDPM.exe --help

# Калибровка параметров (требуется набор тестовых изображений)
# См. DPMUtils.h::CalibrateParameters()

# Пакетная обработка
# См. DPMUtils.h::BatchProcess()
```

## Контакты и поддержка

- Документация: README_DPM.md
- Исходный код: DPMPreprocessing.h, DPMUtils.h
- Пример использования: ZXingOpenCVDPM.cpp
