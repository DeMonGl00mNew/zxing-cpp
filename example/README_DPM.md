# DPM (Direct Part Mark) DataMatrix Reader

Расширенная версия ZXingOpenCV с предобработкой для чтения DataMatrix кодов, 
выбитых на металлических поверхностях (DPM-маркировка).

## Особенности

- **Удаление бликов** с металлической поверхности
- **Адаптивная бинаризация** для неравномерного освещения
- **Морфологические операции** для заполнения пробелов в точках
- **Поддержка фиксированного размера** 14x14 для оптимизации
- **Режим отладки** с визуализацией этапов предобработки

## Сборка

### Требования

- CMake 3.15+
- OpenCV 4.x (установлен через vcpkg)
- ZXing-cpp

### Компиляция

```bash
cd c:\Projects\CPP\zxing-cpp
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=<path_to_vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build . --config Release
```

После сборки будут доступны два исполняемых файла:
- `ZXingOpenCV.exe` - оригинальная версия
- `ZXingOpenCVDPM.exe` - версия с DPM-предобработкой

## Использование

### Быстрый старт

```bash
# Запуск с камеры (режим DPM по умолчанию)
ZXingOpenCVDPM.exe

# Запуск с камеры 1
ZXingOpenCVDPM.exe -cam 1

# Обработка изображения
ZXingOpenCVDPM.exe -img metal_part.png

# Обработка видео
ZXingOpenCVDPM.exe -video recording.avi
```

### Режимы работы

| Режим | Описание | Когда использовать |
|-------|----------|-------------------|
| `-dpm` | Стандартная DPM-предобработка | Обычные металлические поверхности |
| `-dpm14x14` | Оптимизирована для 14x14 | Известен точный размер маркировки |
| `-debug` | Визуализация этапов | Настройка параметров |
| `-none` | Без предобработки | Чистые изображения без бликов |

### Параметры предобработки

```bash
# Размер ядра морфологических операций (3-15)
-morph <size>

# Размер окна адаптивной бинаризации (5-51)
-adaptive <size>

# Порог детекции бликов (128-255)
-highlight <threshold>
```

### Опции ZXing

```bash
# Более тщательный поиск (медленнее, но точнее)
-tryHarder

# Чистый штрих-код (без перспективных искажений)
-pure
```

## Примеры использования

### Пример 1: Базовое использование

```bash
ZXingOpenCVDPM.exe -dpm -cam 0
```

Запускает захват с камеры 0 с стандартной DPM-предобработкой.

### Пример 2: Обработка изображения с сохранением результата

```bash
ZXingOpenCVDPM.exe -dpm -img part.png -out result.png
```

Обрабатывает изображение и сохраняет результат с нарисованными кодами.

### Пример 3: Настройка для специфичной поверхности

```bash
ZXingOpenCVDPM.exe -dpm14x14 -morph 5 -adaptive 21 -highlight 220 -img test.png
```

- `-morph 5` - увеличенное ядро для крупных точек
- `-adaptive 21` - большее окно для сглаживания освещения
- `-highlight 220` - более чувствительная детекция бликов

### Пример 4: Отладка и визуализация

```bash
ZXingOpenCVDPM.exe -debug -img metal.png
```

Показывает 6 этапов предобработки:
1. Grayscale - конвертация в оттенки серого
2. Bilateral Filter - сглаживание с сохранением краёв
3. Remove Highlights - удаление бликов
4. CLAHE - усиление контраста
5. Adaptive Threshold - бинаризация
6. Morphology - морфологические операции

### Пример 5: Тщательный поиск с несколькими попытками

```bash
ZXingOpenCVDPM.exe -dpm -tryHarder -video inspection.mp4
```

Использует все алгоритмы детекции включая fallback.

## Алгоритм предобработки

```
Исходное изображение (BGR/Color)
         │
         ▼
┌─────────────────┐
│ 1. Grayscale    │ Конвертация в оттенки серого
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ 2. Bilateral    │ Сглаживание с сохранением краёв
│    Filter       │ (удаляет шум, сохраняет границы точек)
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ 3. Remove       │ Детекция и удаление бликов
│    Highlights   │ (inpainting ярких областей)
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ 4. CLAHE        │ Усиление локального контраста
│    (Contrast    │ (адаптивная эквализация гистограммы)
│     Limited     │
│     Adaptive    │
│     Histogram   │
│     Equalization)│
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ 5. Adaptive     │ Бинаризация с локальным порогом
│    Threshold    │ (метод Брэдли/Саувола)
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ 6. Morphology   │ Close (заполнение дыр) +
│    (Close+Open) │ Open (удаление шума)
└────────┬────────┘
         │
         ▼
Бинарное изображение → ZXing Decoder
```

## Рекомендации для DPM

### Освещение

- **Избегайте прямых бликов** - используйте рассеянное освещение
- **Поляризационный фильтр** - уменьшает блики на этапе съёмки
- **Несколько источников** - равномерное освещение с разных углов

### Настройка параметров

| Проблема | Решение |
|----------|---------|
| Много ложных срабатываний | Увеличить `-highlight`, уменьшить `-morph` |
| Не детектируются коды | Увеличить `-morph`, уменьшить `-adaptive` |
| Разрывы в точках | Увеличить `-morph` до 5-7 |
| Шум вокруг кода | Добавить `-morph 2` (Open) |

### Для 14x14

Если известен точный размер маркировки:

```bash
ZXingOpenCVDPM.exe -dpm14x14 -morph 3 -adaptive 15
```

Это оптимизирует:
- Размер ядра морфологии
- Размер окна бинаризации
- Радиус удаления бликов

## Структура файлов

```
example/
├── ZXingOpenCVDPM.cpp      # Основной файл с DPM-логикой
├── DPMPreprocessing.h      # Библиотека функций предобработки
├── ZXingOpenCV.cpp         # Оригинальная версия
├── ZXingOpenCV.h           # Заголовок оригинальной версии
└── README_DPM.md           # Этот файл
```

## API для программистов

### Базовое использование в коде

```cpp
#include "DPMPreprocessing.h"
#include "ZXingOpenCV.h"

cv::Mat image = cv::imread("metal_part.png");

// Настройка параметров
DPM::PreprocessingParams params;
params.morphKernelSize = 5;
params.adaptiveThresholdBlockSize = 21;
params.highlightThreshold = 220;

// Предобработка
cv::Mat binary = DPM::PreprocessDPM(image, params);

// Декодирование
ZXing::ImageView imageView(binary.data, binary.cols, binary.rows, 
                           ZXing::ImageFormat::Lum);
auto barcodes = ZXing::ReadBarcodes(imageView);

for (const auto& barcode : barcodes) {
    std::cout << barcode.text() << std::endl;
}
```

### Для 14x14

```cpp
cv::Mat binary = DPM::PreprocessDataMatrix14x14(image, 0);
```

### Визуализация для отладки

```cpp
cv::Mat stages = DPM::VisualizePreprocessingStages(image);
cv::imshow("Stages", stages);
cv::waitKey(0);
```

## Диагностика проблем

### Код не детектируется

1. Запустите в режиме `-debug`
2. Проверьте, виден ли L-паттерн на этапе 6
3. Если нет:
   - Увеличьте `-highlight` (меньше бликов)
   - Увеличьте `-morph` (лучше заполнение)
   - Уменьшите `-adaptive` (более локальный порог)

### Ложные срабатывания

1. Уменьшите `-morph` (меньше заполнения)
2. Увеличьте `-highlight` (строже к бликам)
3. Добавьте `-pure` если код чистый

### Медленная работа

1. Уберите `-tryHarder`
2. Уменьшите разрешение камеры
3. Используйте `-dpm14x14` (быстрее для фиксированного размера)

## Литература

- ISO/IEC 16022:2006 - Data Matrix specification
- Sauvola, J. "Document Image Binarization by Enhanced Adaptive Thresholding"
- Bradley, D. "Adaptive Thresholding Using the Integral Image"

## Лицензия

Apache-2.0 (как и основной проект zxing-cpp)
