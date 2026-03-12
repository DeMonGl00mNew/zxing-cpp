/*
 * ZXingOpenCV с предобработкой для DPM (Direct Part Mark)
 * 
 * Эта версия использует OpenCV для предобработки изображений перед
 * декодированием DataMatrix кодов, выбитых на металлических поверхностях.
 * 
 * Особенности:
 * - Удаление бликов с металлической поверхности
 * - Адаптивная бинаризация для неравномерного освещения
 * - Морфологические операции для заполнения пробелов в точках
 * - Поддержка фиксированного размера DataMatrix 14x14
 * 
 * Автор: Assistant
 * Лицензия: Apache-2.0
 */

#include "ZXingOpenCV.h"
#include "DPMPreprocessing.h"

#include <iostream>
#include <string>
#include <vector>

using namespace cv;
using namespace std;

/**
 * Режимы работы предобработки
 */
enum class PreprocessingMode {
    None,           // Без предобработки (оригинальный ZXingOpenCV)
    DPM,            // Стандартная DPM-предобработка
    DPM14x14,       // Оптимизированная для 14x14
    Debug           // Режим отладки с визуализацией
};

/**
 * Парсер аргументов командной строки
 */
struct CommandLineOptions {
    PreprocessingMode mode = PreprocessingMode::DPM;
    bool useCamera = true;
    string inputFile;
    string outputFile;
    int morphKernelSize = 3;
    int adaptiveBlockSize = 15;
    double adaptiveC = 5.0;
    int highlightThreshold = 240;
    bool tryHarder = false;
    bool pureBarcode = false;
};

void printUsage(const char* programName)
{
    cout << "Использование:\n"
         << "  " << programName << " [опции]\n\n"
         << "Режимы работы:\n"
         << "  (без аргументов)  - Запуск с камеры с DPM-предобработкой\n"
         << "  -none             - Без предобработки (оригинальный режим)\n"
         << "  -dpm              - DPM-предобработка (по умолчанию)\n"
         << "  -dpm14x14         - DPM для кодов 14x14\n"
         << "  -debug            - Режим отладки с визуализацией этапов\n\n"
         << "Входные данные:\n"
         << "  -cam <id>         - Использовать камеру (id по умолчанию 0)\n"
         << "  -img <file>       - Обработать изображение из файла\n"
         << "  -video <file>     - Обработать видеофайл\n\n"
         << "Параметры предобработки:\n"
         << "  -morph <size>     - Размер ядра морфологии (3-15, по умолчанию 3)\n"
         << "  -adaptive <size>  - Размер окна адаптивной бинаризации (5-51, по умолчанию 15)\n"
         << "  -highlight <thr>  - Порог детекции бликов (128-255, по умолчанию 240)\n\n"
         << "Опции ZXing:\n"
         << "  -tryHarder        - Более тщательный поиск (медленнее)\n"
         << "  -pure             - Чистый штрих-код (без перспективы)\n\n"
         << "Выходные данные:\n"
         << "  -out <file>       - Сохранить результат в файл\n\n"
         << "Примеры:\n"
         << "  " << programName << " -dpm14x14 -img metal_part.png -out result.png\n"
         << "  " << programName << " -cam 1 -morph 5 -tryHarder\n"
         << "  " << programName << " -debug -img test.png\n";
}

bool parseCommandLine(int argc, char** argv, CommandLineOptions& options)
{
    if (argc < 2)
        return true; // Использование по умолчанию
    
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            return false;
        }
        else if (arg == "-none") {
            options.mode = PreprocessingMode::None;
        }
        else if (arg == "-dpm") {
            options.mode = PreprocessingMode::DPM;
        }
        else if (arg == "-dpm14x14") {
            options.mode = PreprocessingMode::DPM14x14;
        }
        else if (arg == "-debug") {
            options.mode = PreprocessingMode::Debug;
        }
        else if (arg == "-cam" && i + 1 < argc) {
            options.useCamera = true;
            // Пропускаем ID камеры (используем 0 по умолчанию)
            ++i;
        }
        else if (arg == "-img" && i + 1 < argc) {
            options.useCamera = false;
            options.inputFile = argv[++i];
        }
        else if (arg == "-video" && i + 1 < argc) {
            options.useCamera = false;
            options.inputFile = argv[++i];
        }
        else if (arg == "-out" && i + 1 < argc) {
            options.outputFile = argv[++i];
        }
        else if (arg == "-morph" && i + 1 < argc) {
            options.morphKernelSize = stoi(argv[++i]);
        }
        else if (arg == "-adaptive" && i + 1 < argc) {
            options.adaptiveBlockSize = stoi(argv[++i]);
        }
        else if (arg == "-highlight" && i + 1 < argc) {
            options.highlightThreshold = stoi(argv[++i]);
        }
        else if (arg == "-tryHarder") {
            options.tryHarder = true;
        }
        else if (arg == "-pure") {
            options.pureBarcode = true;
        }
        else {
            cerr << "Неизвестный аргумент: " << arg << endl;
            return false;
        }
    }
    
    return true;
}

/**
 * Создание параметров предобработки из опций командной строки
 */
DPM::PreprocessingParams createPreprocessingParams(const CommandLineOptions& options)
{
    DPM::PreprocessingParams params;
    params.enabled = (options.mode != PreprocessingMode::None);
    params.morphKernelSize = options.morphKernelSize;
    params.adaptiveThresholdBlockSize = options.adaptiveBlockSize;
    params.highlightThreshold = options.highlightThreshold;
    
    // Настройка для режима 14x14
    if (options.mode == PreprocessingMode::DPM14x14) {
        params.morphOperation = 1; // Close
        params.bilateralFilterSigma = 75.0;
    } else {
        params.morphOperation = 3; // Close + Open
        params.bilateralFilterSigma = 50.0;
    }
    
    return params;
}

/**
 * Применение предобработки в зависимости от режима
 */
cv::Mat applyPreprocessing(const cv::Mat& image, const CommandLineOptions& options)
{
    auto params = createPreprocessingParams(options);
    
    switch (options.mode) {
    case PreprocessingMode::None:
        return image.clone();
        
    case PreprocessingMode::DPM:
        return DPM::PreprocessDPM(image, params);
        
    case PreprocessingMode::DPM14x14:
        return DPM::PreprocessDataMatrix14x14(image, 0, params);
        
    case PreprocessingMode::Debug:
        return DPM::VisualizePreprocessingStages(image, params);
        
    default:
        return image.clone();
    }
}

/**
 * Расширенная версия ReadBarcodes с предобработкой
 */
ZXing::Barcodes ReadBarcodesWithPreprocessing(const cv::Mat& image, 
                                              const CommandLineOptions& options,
                                              const ZXing::ReaderOptions& readerOptions = {})
{
    // Применяем предобработку
    cv::Mat processed = applyPreprocessing(image, options);
    
    // Если режим отладки, показываем этапы и возвращаем пустой результат
    if (options.mode == PreprocessingMode::Debug) {
        imshow("Preprocessing Stages", processed);
        return {};
    }
    
    // Конвертируем processed в формат для ZXing
    ZXing::ImageView imageView(processed.data, processed.cols, processed.rows, 
                               ZXing::ImageFormat::Lum);
    
    // Настраиваем опции ZXing
    ZXing::ReaderOptions opts = readerOptions;
    opts.setTryHarder(options.tryHarder)
        .setIsPure(options.pureBarcode)
        .setFormats(ZXing::BarcodeFormat::DataMatrix);
    
    return ZXing::ReadBarcodes(imageView, opts);
}

/**
 * Расширенная версия DrawBarcode с информацией о предобработке
 */
void DrawBarcodeWithInfo(cv::Mat& img, const ZXing::Barcode& barcode, 
                         const CommandLineOptions& options)
{
    auto pos = barcode.position();
    auto zx2cv = [](ZXing::PointI p) { return cv::Point(p.x, p.y); };
    auto contour = std::vector<cv::Point>{
        zx2cv(pos[0]), zx2cv(pos[1]), 
        zx2cv(pos[2]), zx2cv(pos[3])
    };
    const auto* pts = contour.data();
    int npts = contour.size();
    
    // Рисуем контур
    cv::polylines(img, &pts, &npts, 1, true, CV_RGB(0, 255, 0), 2);

    // Формируем текст с дополнительной информацией
    string text = barcode.text();
    string format = ToString(barcode.format());

    // Добавляем информацию о формате и версии
    if (barcode.isValid()) {
        text += " [" + format + "]";
        auto version = barcode.extra(ZXing::BarcodeExtra::Version);
        if (!version.empty())
            text += " v" + version;
    }

    // Рисуем текст
    cv::putText(img, text, zx2cv(pos[3]) + cv::Point(0, 20),
               cv::FONT_HERSHEY_DUPLEX, 0.5, CV_RGB(0, 255, 0), 1);

    // Рисуем информацию о режиме предобработки в углу
    static const string modeNames[] = {
        "None", "DPM", "DPM 14x14", "Debug"
    };
    string modeInfo = "Mode: " + modeNames[static_cast<int>(options.mode)];
    cv::putText(img, modeInfo, cv::Point(10, 30),
               cv::FONT_HERSHEY_SIMPLEX, 0.6, CV_RGB(255, 255, 0), 2);
}

/**
 * Обработка одного кадра/изображения
 */
void processFrame(cv::Mat& image, const CommandLineOptions& options)
{
    auto barcodes = ReadBarcodesWithPreprocessing(image, options);

    for (auto& barcode : barcodes) {
        DrawBarcodeWithInfo(image, barcode, options);

        // Вывод информации о найденном коде
        cout << "Найден код: " << barcode.text() << endl;
        cout << "  Формат: " << ToString(barcode.format()) << endl;
        cout << "  Размер: " << barcode.bytes().size() << " байт" << endl;
        auto version = barcode.extra(ZXing::BarcodeExtra::Version);
        if (!version.empty())
            cout << "  Версия: " << version << endl;
        cout << endl;
    }

    if (barcodes.empty() && options.mode != PreprocessingMode::Debug) {
        cv::putText(image, "No codes detected", cv::Point(10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.6, CV_RGB(0, 0, 255), 2);
    }
}

/**
 * Запуск с камеры
 */
int runCamera(const CommandLineOptions& options)
{
    namedWindow("DPM Barcode Reader", WINDOW_NORMAL);
    
    Mat image;
    VideoCapture cap(0);
    
    if (!cap.isOpened()) {
        cerr << "Ошибка: не удалось открыть камеру" << endl;
        return 1;
    }
    
    // Настройка параметров камеры
    cap.set(CAP_PROP_FRAME_WIDTH, 1280);
    cap.set(CAP_PROP_FRAME_HEIGHT, 720);
    cap.set(CAP_PROP_AUTO_EXPOSURE, 3); // Ручная экспозиция
    cap.set(CAP_PROP_EXPOSURE, -6);     // Уменьшаем экспозицию для металла
    
    cout << "Камера открыта. Нажмите ESC для выхода.\n"
         << "Режим: " << (options.mode == PreprocessingMode::None ? "Без предобработки" : 
                         options.mode == PreprocessingMode::DPM14x14 ? "DPM 14x14" : "DPM") 
         << endl;
    
    while (waitKey(25) != 27) {
        cap >> image;
        
        if (image.empty())
            continue;
        
        processFrame(image, options);
        imshow("DPM Barcode Reader", image);
    }
    
    return 0;
}

/**
 * Обработка изображения из файла
 */
int runImageFile(const CommandLineOptions& options)
{
    Mat image = imread(options.inputFile);
    
    if (image.empty()) {
        cerr << "Ошибка: не удалось загрузить изображение '" 
             << options.inputFile << "'" << endl;
        return 1;
    }
    
    cout << "Обработка изображения: " << options.inputFile << endl;
    cout << "Размер: " << image.cols << "x" << image.rows << endl;
    cout << "Режим предобработки: " 
         << (options.mode == PreprocessingMode::None ? "Без предобработки" :
             options.mode == PreprocessingMode::DPM14x14 ? "DPM 14x14" : "DPM")
         << endl << endl;
    
    processFrame(image, options);
    
    // Сохранение результата
    if (!options.outputFile.empty()) {
        imwrite(options.outputFile, image);
        cout << "Результат сохранён: " << options.outputFile << endl;
    }
    
    // Отображение
    namedWindow("Result", WINDOW_NORMAL);
    imshow("Result", image);
    waitKey(0);
    
    return 0;
}

/**
 * Обработка видеофайла
 */
int runVideoFile(const CommandLineOptions& options)
{
    namedWindow("DPM Barcode Reader", WINDOW_NORMAL);
    
    Mat image;
    VideoCapture cap(options.inputFile);
    
    if (!cap.isOpened()) {
        cerr << "Ошибка: не удалось открыть видеофайл '" 
             << options.inputFile << "'" << endl;
        return 1;
    }
    
    cout << "Видео открыто. Нажмите ESC для выхода.\n";
    
    while (waitKey(25) != 27) {
        cap >> image;
        
        if (image.empty()) {
            // Конец видео
            break;
        }
        
        processFrame(image, options);
        imshow("DPM Barcode Reader", image);
    }
    
    return 0;
}

int main(int argc, char** argv)
{
    CommandLineOptions options;
    
    if (!parseCommandLine(argc, argv, options)) {
        printUsage(argv[0]);
        return 1;
    }
    
    // Запуск в соответствующем режиме
    if (options.useCamera) {
        return runCamera(options);
    } else if (!options.inputFile.empty()) {
        // Проверяем расширение файла для определения типа
        string ext = options.inputFile.substr(options.inputFile.find_last_of(".") + 1);
        if (ext == "mp4" || ext == "avi" || ext == "mov" || ext == "mkv") {
            return runVideoFile(options);
        } else {
            return runImageFile(options);
        }
    } else {
        // По умолчанию - камера
        return runCamera(options);
    }
}
