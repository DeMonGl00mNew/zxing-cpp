# Обзор созданных файлов для DPM (Direct Part Mark)

## 📁 Структура файлов

```
example/
│
├── 📄 DPMPreprocessing.h          # Библиотека функций предобработки
├── 📄 DPMUtils.h                  # Утилиты для калибровки и статистики
├── 📄 ZXingOpenCVDPM.cpp          # Основная программа с DPM-поддержкой
├── 📄 ZXingDPMDemo.cpp            # Демо-пример с синтетическим кодом
│
├── 📄 ZXingOpenCV.cpp             # Оригинальная версия (существующая)
├── 📄 ZXingOpenCV.h               # Заголовок оригинальной версии
│
├── 📖 README_DPM.md               # Полная документация
├── 📖 QUICKSTART_DPM.md           # Быстрый старт
├── 📖 FILES_DPM.md                # Этот файл
│
└── 🧪 test_dpm_preprocessing.py   # Python-тест (опционально)

build/example/ (после сборки)
│
├── 🚀 Release/ZXingOpenCVDPM.exe  # Основная программа
├── 🚀 Release/ZXingDPMDemo.exe    # Демо-пример
├── 📄 DPMPreprocessing.h          # Копия заголовка
├── 📄 DPMUtils.h                  # Копия заголовка
└── 📄 README_DPM.md               # Копия документации
```

---

## 📄 Описание файлов

### 1. DPMPreprocessing.h

**Назначение:** Основная библиотека функций предобработки

**Ключевые функции:**

```cpp
namespace DPM {

// Параметры предобработки
struct PreprocessingParams {
    int adaptiveThresholdBlockSize = 15;  // Размер окна бинаризации
    double adaptiveThresholdC = 5.0;       // Константа бинаризации
    int morphKernelSize = 3;               // Размер ядра морфологии
    int morphOperation = 1;                // 0=none, 1=close, 2=open, 3=both
    int highlightThreshold = 240;          // Порог детекции бликов
    int highlightInpaintRadius = 3;        // Радиус удаления бликов
    double bilateralFilterSigma = 50.0;    // Сила bilateral фильтра
    bool enabled = true;                   // Включить предобработку
};

// Основная функция предобработки
cv::Mat PreprocessDPM(const cv::Mat& src, const PreprocessingParams& params = {});

// Оптимизирована для 14x14
cv::Mat PreprocessDataMatrix14x14(const cv::Mat& src, int expectedModuleSize = 0, ...);

// Визуализация этапов (для отладки)
cv::Mat VisualizePreprocessingStages(const cv::Mat& src, ...);

// Отдельные этапы (можно использовать по отдельности)
cv::Mat RemoveHighlights(...);           // Удаление бликов
cv::Mat AdaptiveThreshold(...);          // Адаптивная бинаризация
cv::Mat SauvolaThreshold(...);           // Бинаризация Саувола
cv::Mat MorphologicalOperations(...);    // Морфология
cv::Mat BilateralFilter(...);            // Bilateral фильтр
cv::Mat EnhanceContrastCLAHE(...);       // Усиление контраста

} // namespace DPM
```

**Когда использовать:**
- ✅ Базовая предобработка для DPM
- ✅ Удаление бликов с металла
- ✅ Адаптация к неравномерному освещению

---

### 2. DPMUtils.h

**Назначение:** Дополнительные утилиты для калибровки и статистики

**Ключевые функции:**

```cpp
namespace DPM {

// Статистика обработки
struct Statistics {
    int totalImages = 0;
    int successful = 0;
    int failed = 0;
    double avgTime = 0.0;
    std::vector<std::string> successTexts;
    std::vector<std::string> failedFiles;
};

// Пакетная обработка
Statistics BatchProcess(const std::vector<std::string>& imagePaths,
                        const PreprocessingParams& params, ...);

// Калибровка параметров (перебор)
CalibrationResult CalibrateParameters(const std::vector<std::string>& imagePaths,
                                       const std::string& expectedText = "");

// Сохранение статистики в CSV
void SaveStatisticsToCSV(const Statistics& stats, const std::string& filename);

// Создание мозаики этапов
void CreatePreprocessingMosaic(...);

// Тест на синтетическом изображении
bool TestOnSynthetic(int size = 14, int moduleSize = 10, ...);

} // namespace DPM
```

**Когда использовать:**
- ✅ Подбор оптимальных параметров
- ✅ Обработка набора изображений
- ✅ Сравнение разных конфигураций
- ✅ Тестирование перед развёртыванием

---

### 3. ZXingOpenCVDPM.cpp

**Назначение:** Основная программа для чтения DPM-кодов

**Возможности:**
- Захват с камеры
- Обработка изображений из файла
- Обработка видеофайлов
- Режим отладки с визуализацией
- Настройка параметров через командную строку

**Режимы работы:**
```bash
-none         # Без предобработки
-dpm          # Стандартная DPM-предобработка
-dpm14x14     # Оптимизирована для 14x14
-debug        # Визуализация этапов
```

**Параметры:**
```bash
-morph <size>         # Размер ядра морфологии (3-15)
-adaptive <size>      # Размер окна бинаризации (5-51)
-highlight <thr>      # Порог детекции бликов (128-255)
-tryHarder            # Тщательный поиск
-pure                 # Чистый код (без перспективы)
-img <file>           # Обработать изображение
-video <file>         # Обработать видео
-cam <id>             # Использовать камеру
-out <file>           # Сохранить результат
```

**Когда использовать:**
- ✅ Чтение кодов с камеры в реальном времени
- ✅ Обработка сохранённых изображений
- ✅ Настройка и тестирование параметров
- ✅ Отладка и визуализация

---

### 4. ZXingDPMDemo.cpp

**Назначение:** Демо-пример с синтетическим DataMatrix

**Что делает:**
1. Создаёт синтетическое изображение DataMatrix 14x14
2. Добавляет шум (текстура металла)
3. Добавляет блики
4. Применяет предобработку
5. Пытается декодировать
6. Сохраняет результаты
7. Показывает окна с результатами

**Выходные файлы:**
- `synthetic_datamatrix.png` - исходное с шумом и бликами
- `synthetic_processed.png` - после предобработки
- `synthetic_stages.png` - 6 этапов предобработки

**Когда использовать:**
- ✅ Проверка работоспособности
- ✅ Демонстрация возможностей
- ✅ Тестирование параметров
- ✅ Обучение

---

### 5. README_DPM.md

**Назначение:** Полная документация

**Содержание:**
- Описание возможностей
- Инструкция по сборке
- Примеры использования
- Описание алгоритма
- Рекомендации для DPM
- Диагностика проблем
- API для разработчиков

**Когда использовать:**
- ✅ Подробное изучение возможностей
- ✅ Настройка под конкретную задачу
- ✅ Решение проблем

---

### 6. QUICKSTART_DPM.md

**Назначение:** Быстрый старт

**Содержание:**
- Команды для сборки
- Базовые примеры использования
- Таблица решения проблем
- Краткий API

**Когда использовать:**
- ✅ Быстрый запуск
- ✅ Справочник команд

---

## 🚀 Сценарии использования

### Сценарий 1: Быстрое тестирование

```bash
# 1. Сборка
cd c:\Projects\CPP\zxing-cpp\build
cmake --build . --config Release

# 2. Запуск демо
example\Release\ZXingDPMDemo.exe

# 3. Проверка результатов
# Откроются окна с результатами, файлы сохранятся в текущей директории
```

---

### Сценарий 2: Чтение с камеры

```bash
# 1. Запуск с камеры (режим по умолчанию)
example\Release\ZXingOpenCVDPM.exe -dpm14x14

# 2. Если не детектируется - настройка параметров
example\Release\ZXingOpenCVDPM.exe -dpm14x14 -morph 5 -highlight 220

# 3. Для сложных случаев
example\Release\ZXingOpenCVDPM.exe -dpm14x14 -tryHarder -morph 7
```

---

### Сценарий 3: Обработка изображения

```bash
# 1. Базовая обработка
example\Release\ZXingOpenCVDPM.exe -dpm -img part.png -out result.png

# 2. С настройкой параметров
example\Release\ZXingOpenCVDPM.exe -dpm -morph 5 -adaptive 21 -img part.png

# 3. Отладка - визуализация этапов
example\Release\ZXingOpenCVDPM.exe -debug -img part.png
```

---

### Сценарий 4: Калибровка параметров

```cpp
#include "DPMUtils.h"

int main() {
    std::vector<std::string> testImages = {
        "test1.png", "test2.png", "test3.png"
    };
    
    // Автоматическая калибровка
    auto result = DPM::CalibrateParameters(testImages, "EXPECTED_TEXT");
    
    std::cout << "Лучшие параметры:\n";
    std::cout << "  morph: " << result.bestParams.morphKernelSize << "\n";
    std::cout << "  adaptive: " << result.bestParams.adaptiveThresholdBlockSize << "\n";
    std::cout << "  highlight: " << result.bestParams.highlightThreshold << "\n";
    std::cout << "  Успешность: " << result.successRate << "%\n";
    
    return 0;
}
```

---

### Сценарий 5: Пакетная обработка

```cpp
#include "DPMUtils.h"

int main() {
    std::vector<std::string> images = {
        "batch/img1.png", "batch/img2.png", "batch/img3.png"
    };
    
    DPM::PreprocessingParams params;
    params.morphKernelSize = 5;
    params.adaptiveThresholdBlockSize = 21;
    
    auto stats = DPM::BatchProcess(images, params);
    
    DPM::SaveStatisticsToCSV(stats, "results.csv");
    
    return 0;
}
```

---

## 🔧 Интеграция в существующий проект

### Вариант 1: Копирование заголовков

```bash
# Скопируйте заголовки в свой проект
cp example/DPMPreprocessing.h your_project/include/
cp example/DPMUtils.h your_project/include/
```

```cpp
// В вашем коде
#include "DPMPreprocessing.h"

cv::Mat image = cv::imread("metal_part.png");
cv::Mat binary = DPM::PreprocessDPM(image);
// Далее используйте binary с ZXing
```

---

### Вариант 2: Подключение как библиотека

```cmake
# В вашем CMakeLists.txt
add_library(DPMPreprocessing INTERFACE)
target_include_directories(DPMPreprocessing INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/example)
target_link_libraries(DPMPreprocessing INTERFACE ZXing::ZXing opencv_core opencv_imgproc)

# Использование
target_link_libraries(your_target DPMPreprocessing)
```

---

## 📊 Сравнение версий

| Функция | ZXingOpenCV | ZXingOpenCVDPM | ZXingDPMDemo |
|---------|-------------|----------------|--------------|
| Предобработка | ❌ | ✅ | ✅ |
| Камера | ✅ | ✅ | ❌ |
| Из файла | ✅ | ✅ | ❌ |
| Видео | ✅ | ✅ | ❌ |
| Отладка | ❌ | ✅ | ✅ |
| Синтетический тест | ❌ | ❌ | ✅ |
| Настройка параметров | ❌ | ✅ | ❌ |
| Калибровка | ❌ | ❌ | ❌¹ |

¹ Доступна через DPMUtils.h

---

## 🎯 Рекомендации для вашего случая (14x14, металл, блики)

### Стартовая конфигурация

```bash
ZXingOpenCVDPM.exe -dpm14x14 -morph 3 -adaptive 15 -highlight 240
```

### Если много бликов

```bash
-morph 5 -highlight 220 -adaptive 21
```

### Если код не детектируется

```bash
-tryHarder -dpm14x14 -morph 5 -adaptive 21
```

### Для чистых изображений

```bash
-none  # используйте оригинальный ZXingOpenCV
```

---

## 📞 Поддержка

- **Документация:** README_DPM.md
- **Быстрый старт:** QUICKSTART_DPM.md
- **API:** DPMPreprocessing.h, DPMUtils.h
- **Примеры:** ZXingOpenCVDPM.cpp, ZXingDPMDemo.cpp

---

## ✅ Чек-лист после сборки

- [ ] `ZXingOpenCVDPM.exe` собран
- [ ] `ZXingDPMDemo.exe` собран
- [ ] Демо-пример работает (создаёт файлы)
- [ ] Камера работает (если используется)
- [ ] Обработка из файла работает
- [ ] Режим отладки показывает этапы

---

**Удачи в чтении DPM-кодов! 🎉**
