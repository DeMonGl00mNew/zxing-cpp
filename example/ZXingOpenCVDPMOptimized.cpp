/*
 * ZXingOpenCV с оптимизированной DPM предобработкой
 * (на основе ScannerActivity.kt)
 * 
 * Эта версия использует быстрый перебор морфологических операций
 * вместо сложной предобработки. Работает значительно быстрее.
 * 
 * Особенности:
 * - Gaussian Blur (быстрее bilateral)
 * - Перебор морфологии: Erode/Dilate с разными ядрами
 * - Простой контроль контраста
 * - 3 режима: чёрные точки, белые точки, оба
 * 
 * Автор: Assistant (на основе ScannerActivity.kt)
 * Лицензия: Apache-2.0
 */

#include "ZXingOpenCV.h"
#include "DPMPreprocessingOptimized.h"

#include <iostream>
#include <string>
#include <vector>

using namespace cv;
using namespace std;

/**
 * Режимы работы предобработки
 */
enum class PreprocessingMode {
    None,               // Без предобработки
    Optimized,          // Оптимизированная (быстрая)
    Optimized14x14,     // Для 14x14
    Smart,              // С автовыбором параметров
    Variants,           // Показать все варианты
    Debug               // Визуализация
};

/**
 * Парсер аргументов командной строки
 */
struct CommandLineOptions {
    PreprocessingMode mode = PreprocessingMode::Optimized;
    bool useCamera = true;
    string inputFile;
    string outputFile;
    
    // Параметры морфологии
    int morphType = -1;     // -1=auto, 0=erode, 1=dilate
    int morphKernel1 = 0;   // Первое ядро
    int morphKernel2 = 3;   // Второе ядро
    
    // Параметры контраста
    double contrastAlpha = 1.0;
    
    // Gaussian blur
    bool useGaussianBlur = true;
    int gaussianKernelSize = 3;
    
    // Опции ZXing
    bool tryHarder = false;
    bool pureBarcode = false;
    int maxVariants = 6;    // Количество вариантов для перебора
    
    // Показывать обработанное изображение вместо оригинала
    bool showProcessed = false;
};

void printUsage(const char* programName)
{
    cout << "Использование:\n"
         << "  " << programName << " [опции]\n\n"
         << "Режимы работы:\n"
         << "  (без аргументов)  - Оптимизированная предобработка (быстро)\n"
         << "  -none             - Без предобработки\n"
         << "  -opt              - Оптимизированная (по умолчанию)\n"
         << "  -opt14x14         - Для кодов 14x14\n"
         << "  -smart            - С автовыбором параметров\n"
         << "  -variants         - Перебор вариантов\n"
         << "  -debug            - Визуализация вариантов\n\n"
         << "Входные данные:\n"
         << "  -cam <id>         - Использовать камеру\n"
         << "  -img <file>       - Обработать изображение\n"
         << "  -video <file>     - Обработать видео\n\n"
         << "Параметры морфологии:\n"
         << "  -morph <type>     - Тип: -1=auto, 0=erode, 1=dilate\n"
         << "  -kernel1 <n>      - Первое ядро (0-30)\n"
         << "  -kernel2 <n>      - Второе ядро (3-20)\n\n"
         << "Контраст:\n"
         << "  -contrast <alpha> - Контраст (0.5-3.0, по умолчанию 1.0)\n\n"
         << "Опции ZXing:\n"
         << "  -tryHarder        - Тщательный поиск\n"
         << "  -pure             - Чистый код\n"
         << "  -maxvar <n>       - Макс. вариантов для перебора (2-10)\n\n"
         << "Отображение:\n"
         << "  -show             - Показывать обработанное изображение\n"
         << "  -split            - Разделённый вид (оригинал + обработка)\n\n"
         << "Примеры:\n"
         << "  " << programName << " -opt14x14 -img metal.png\n"
         << "  " << programName << " -smart -cam 1 -tryHarder\n"
         << "  " << programName << " -variants -img test.png\n"
         << "  " << programName << " -opt -show -morph 0 -kernel1 5 -kernel2 3\n";
}

bool parseCommandLine(int argc, char** argv, CommandLineOptions& options)
{
    if (argc < 2)
        return true;
    
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            return false;
        }
        else if (arg == "-none") {
            options.mode = PreprocessingMode::None;
        }
        else if (arg == "-opt") {
            options.mode = PreprocessingMode::Optimized;
        }
        else if (arg == "-opt14x14") {
            options.mode = PreprocessingMode::Optimized14x14;
        }
        else if (arg == "-smart") {
            options.mode = PreprocessingMode::Smart;
        }
        else if (arg == "-variants") {
            options.mode = PreprocessingMode::Variants;
        }
        else if (arg == "-debug") {
            options.mode = PreprocessingMode::Debug;
        }
        else if (arg == "-cam" && i + 1 < argc) {
            options.useCamera = true;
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
            options.morphType = stoi(argv[++i]);
        }
        else if (arg == "-kernel1" && i + 1 < argc) {
            options.morphKernel1 = stoi(argv[++i]);
        }
        else if (arg == "-kernel2" && i + 1 < argc) {
            options.morphKernel2 = stoi(argv[++i]);
        }
        else if (arg == "-contrast" && i + 1 < argc) {
            options.contrastAlpha = stod(argv[++i]);
        }
        else if (arg == "-gauss" && i + 1 < argc) {
            options.gaussianKernelSize = stoi(argv[++i]);
        }
        else if (arg == "-tryHarder") {
            options.tryHarder = true;
        }
        else if (arg == "-pure") {
            options.pureBarcode = true;
        }
        else if (arg == "-maxvar" && i + 1 < argc) {
            options.maxVariants = stoi(argv[++i]);
        }
        else if (arg == "-show") {
            options.showProcessed = true;
        }
        else if (arg == "-split") {
            // Split view будет показывать оба изображения
            options.showProcessed = true;  // Временно используем этот флаг
        }
        else {
            cerr << "Неизвестный аргумент: " << arg << endl;
            return false;
        }
    }
    
    return true;
}

/**
 * Создание параметров предобработки из опций
 */
DPM::DPMParamsOptimized createParams(const CommandLineOptions& options)
{
    DPM::DPMParamsOptimized params;
    params.enabled = (options.mode != PreprocessingMode::None);
    params.morphType = options.morphType;
    params.kernel1 = options.morphKernel1;
    params.kernel2 = options.morphKernel2;
    params.contrastAlpha = options.contrastAlpha;
    params.useGaussianBlur = options.useGaussianBlur;
    params.gaussianKernelSize = options.gaussianKernelSize;
    
    // Для режима 14x14
    if (options.mode == PreprocessingMode::Optimized14x14) {
        params.kernel1 = 0;
        params.kernel2 = 3;
        params.contrastAlpha = 1.2;
    }
    
    return params;
}

/**
 * Применение предобработки в зависимости от режима
 */
cv::Mat applyPreprocessing(const cv::Mat& image, const CommandLineOptions& options)
{
    auto params = createParams(options);
    
    switch (options.mode) {
    case PreprocessingMode::None:
        return image.clone();
        
    case PreprocessingMode::Optimized:
        return DPM::PreprocessDPMOptimized(image, params);
        
    case PreprocessingMode::Optimized14x14:
        return DPM::PreprocessDataMatrix14x14Fast(image, 0);
        
    case PreprocessingMode::Smart:
        return DPM::PreprocessDPMSmart(image);
        
    case PreprocessingMode::Variants:
    case PreprocessingMode::Debug:
        return DPM::VisualizeDPMVariants(image, options.maxVariants);
        
    default:
        return image.clone();
    }
}

/**
 * Расширенная версия ReadBarcodes с перебором вариантов
 */
ZXing::Barcodes ReadBarcodesWithPreprocessing(const cv::Mat& image, 
                                              const CommandLineOptions& options,
                                              const ZXing::ReaderOptions& readerOptions = {})
{
    // Для режима с вариантами - перебираем несколько версий
    if (options.mode == PreprocessingMode::Variants) {
        auto variants = DPM::PreprocessDPMWithVariants(image, options.maxVariants);
        
        ZXing::ReaderOptions opts = readerOptions;
        opts.setTryHarder(options.tryHarder)
            .setIsPure(options.pureBarcode)
            .setFormats(ZXing::BarcodeFormat::DataMatrix);
        
        // Перебираем варианты
        for (size_t i = 0; i < variants.size(); ++i) {
            ZXing::ImageView imageView(variants[i].data, variants[i].cols, variants[i].rows,
                                       ZXing::ImageFormat::Lum);
            auto barcodes = ZXing::ReadBarcodes(imageView, opts);
            
            if (!barcodes.empty()) {
                cout << "  [Вариант " << (i + 1) << "] УСПЕХ!\n";
                return barcodes;
            }
            cout << "  [Вариант " << (i + 1) << "] Не найдено\n";
        }
        
        return {};
    }
    
    // Для остальных режимов - одна предобработка
    cv::Mat processed = applyPreprocessing(image, options);
    
    ZXing::ImageView imageView(processed.data, processed.cols, processed.rows,
                               ZXing::ImageFormat::Lum);
    
    ZXing::ReaderOptions opts = readerOptions;
    opts.setTryHarder(options.tryHarder)
        .setIsPure(options.pureBarcode)
        .setFormats(ZXing::BarcodeFormat::DataMatrix);
    
    return ZXing::ReadBarcodes(imageView, opts);
}

/**
 * Рисование штрих-кода с информацией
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
    
    cv::polylines(img, &pts, &npts, 1, true, CV_RGB(0, 255, 0), 2);
    
    string text = barcode.text();
    string format = ToString(barcode.format());
    
    if (barcode.isValid()) {
        text += " [" + format + "]";
        auto version = barcode.extra(ZXing::BarcodeExtra::Version);
        if (!version.empty())
            text += " v" + version;
    }
    
    cv::putText(img, text, zx2cv(pos[3]) + cv::Point(0, 20),
               cv::FONT_HERSHEY_DUPLEX, 0.5, CV_RGB(0, 255, 0), 1);
    
    // Информация о режиме
    static const string modeNames[] = {
        "None", "Optimized", "Opt14x14", "Smart", "Variants", "Debug"
    };
    string modeInfo = "Mode: " + modeNames[static_cast<int>(options.mode)];
    cv::putText(img, modeInfo, cv::Point(10, 30),
               cv::FONT_HERSHEY_SIMPLEX, 0.6, CV_RGB(255, 255, 0), 2);
}

/**
 * Обработка кадра
 */
void processFrame(cv::Mat& image, const CommandLineOptions& options)
{
    // Применяем предобработку
    cv::Mat processed = applyPreprocessing(image, options);
    
    // Для декодирования используем обработанное изображение
    ZXing::ImageView imageView(processed.data, processed.cols, processed.rows,
                               ZXing::ImageFormat::Lum);
    
    ZXing::ReaderOptions opts;
    opts.setTryHarder(options.tryHarder)
        .setIsPure(options.pureBarcode)
        .setFormats(ZXing::BarcodeFormat::DataMatrix);
    
    auto barcodes = ZXing::ReadBarcodes(imageView, opts);
    
    // Рисуем рамки на том изображении, которое показываем
    cv::Mat& displayImg = options.showProcessed ? processed : image;
    
    // Конвертируем grayscale в BGR для цветных рамок
    cv::Mat displayBGR;
    if (displayImg.channels() == 1) {
        cv::cvtColor(displayImg, displayBGR, cv::COLOR_GRAY2BGR);
    } else {
        displayBGR = displayImg.clone();
    }
    
    // Рисуем рамки на отображаемом изображении
    for (auto& barcode : barcodes) {
        auto pos = barcode.position();
        auto zx2cv = [](ZXing::PointI p) { return cv::Point(p.x, p.y); };
        auto contour = std::vector<cv::Point>{
            zx2cv(pos[0]), zx2cv(pos[1]),
            zx2cv(pos[2]), zx2cv(pos[3])
        };
        const auto* pts = contour.data();
        int npts = contour.size();
        
        cv::polylines(displayBGR, &pts, &npts, 1, true, CV_RGB(0, 255, 0), 2);
        
        string text = barcode.text();
        string format = ToString(barcode.format());
        
        if (barcode.isValid()) {
            text += " [" + format + "]";
            auto version = barcode.extra(ZXing::BarcodeExtra::Version);
            if (!version.empty())
                text += " v" + version;
        }
        
        cv::putText(displayBGR, text, zx2cv(pos[3]) + cv::Point(0, 20),
                   cv::FONT_HERSHEY_DUPLEX, 0.5, CV_RGB(0, 255, 0), 1);
    }
    
    // Информация о режиме
    static const string modeNames[] = {
        "None", "Optimized", "Opt14x14", "Smart", "Variants", "Debug"
    };
    string modeInfo = "Mode: " + modeNames[static_cast<int>(options.mode)];
    cv::putText(displayBGR, modeInfo, cv::Point(10, 30),
               cv::FONT_HERSHEY_SIMPLEX, 0.6, CV_RGB(255, 255, 0), 2);
    
    // Вывод информации о найденном коде в консоль
    if (!barcodes.empty()) {
        for (auto& barcode : barcodes) {
            cout << "Найден код: " << barcode.text() << endl;
            cout << "  Формат: " << ToString(barcode.format()) << endl;
            cout << "  Размер: " << barcode.bytes().size() << " байт" << endl;
            auto version = barcode.extra(ZXing::BarcodeExtra::Version);
            if (!version.empty())
                cout << "  Версия: " << version << endl;
            cout << endl;
        }
    }
    
    if (barcodes.empty() && options.mode != PreprocessingMode::Debug) {
        cv::putText(displayBGR, "No codes detected", cv::Point(10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.6, CV_RGB(0, 0, 255), 2);
    }
    
    // Показываем результат
    if (options.showProcessed && !processed.empty()) {
        imshow("DPM Barcode Reader (Processed)", displayBGR);
    } else {
        imshow("DPM Barcode Reader (Original)", displayBGR);
    }
}

/**
 * Запуск с камеры
 */
int runCamera(const CommandLineOptions& options)
{
    namedWindow("DPM Barcode Reader (Optimized)", WINDOW_NORMAL);
    
    Mat image;
    VideoCapture cap(0);
    
    if (!cap.isOpened()) {
        cerr << "Ошибка: не удалось открыть камеру" << endl;
        return 1;
    }
    
    cap.set(CAP_PROP_FRAME_WIDTH, 1280);
    cap.set(CAP_PROP_FRAME_HEIGHT, 720);
    
    cout << "Камера открыта. Нажмите ESC для выхода.\n"
         << "Режим: " 
         << (options.mode == PreprocessingMode::None ? "Без предобработки" :
             options.mode == PreprocessingMode::Optimized ? "Оптимизированный" :
             options.mode == PreprocessingMode::Optimized14x14 ? "14x14" :
             options.mode == PreprocessingMode::Smart ? "Smart" : "Variants")
         << endl;
    
    while (waitKey(25) != 27) {
        cap >> image;
        
        if (image.empty())
            continue;
        
        processFrame(image, options);
        imshow("DPM Barcode Reader (Optimized)", image);
    }
    
    return 0;
}

/**
 * Обработка изображения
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
    cout << "Режим: " 
         << (options.mode == PreprocessingMode::None ? "Без предобработки" :
             options.mode == PreprocessingMode::Optimized ? "Оптимизированный" :
             options.mode == PreprocessingMode::Optimized14x14 ? "14x14" :
             options.mode == PreprocessingMode::Smart ? "Smart" : "Variants")
         << endl << endl;
    
    processFrame(image, options);
    
    if (!options.outputFile.empty()) {
        imwrite(options.outputFile, image);
        cout << "Результат сохранён: " << options.outputFile << endl;
    }
    
    namedWindow("Result", WINDOW_NORMAL);
    imshow("Result", image);
    waitKey(0);
    
    return 0;
}

int main(int argc, char** argv)
{
    CommandLineOptions options;
    
    if (!parseCommandLine(argc, argv, options)) {
        printUsage(argv[0]);
        return 1;
    }
    
    if (options.useCamera) {
        return runCamera(options);
    } else if (!options.inputFile.empty()) {
        return runImageFile(options);
    } else {
        return runCamera(options);
    }
}
