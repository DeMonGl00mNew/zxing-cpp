zxing_add_package_stb()

include (GNUInstallDirs)

if (ZXING_WRITERS AND ZXING_ENABLE_QRCODE)
    add_executable (ZXingWriter ZXingWriter.cpp)

    target_link_libraries (ZXingWriter ZXing::ZXing stb::stb)

    add_test(NAME ZXingWriterTest COMMAND ZXingWriter qrcode "I have the best words." test.png)

    install(TARGETS ZXingWriter DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if (ZXING_READERS)
    add_executable (ZXingReader ZXingReader.cpp)

    target_link_libraries (ZXingReader ZXing::ZXing stb::stb)

    add_test(NAME ZXingReaderTest COMMAND ZXingReader -fast -format qrcode test.png) # see above
    set_tests_properties(ZXingReaderTest PROPERTIES DEPENDS ZXingWriterTest)

    install(TARGETS ZXingReader DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if (ZXING_READERS)
    find_package(OpenCV QUIET)
    if (OpenCV_FOUND)
        add_executable (ZXingOpenCV ZXingOpenCV.cpp)
        target_include_directories (ZXingOpenCV PRIVATE ${OpenCV_INCLUDE_DIRS})
        target_link_libraries (ZXingOpenCV ZXing::ZXing ${OpenCV_LIBS})

        # DPM-версия с предобработкой для металлических поверхностей
        add_executable (ZXingOpenCVDPM ZXingOpenCVDPM.cpp)
        target_include_directories (ZXingOpenCVDPM PRIVATE ${OpenCV_INCLUDE_DIRS})
        target_link_libraries (ZXingOpenCVDPM ZXing::ZXing ${OpenCV_LIBS})
        target_compile_definitions(ZXingOpenCVDPM PRIVATE ZXING_DPM_SUPPORT)

        # Демо-пример с синтетическим DataMatrix
        add_executable (ZXingDPMDemo ZXingDPMDemo.cpp)
        target_include_directories (ZXingDPMDemo PRIVATE ${OpenCV_INCLUDE_DIRS})
        target_link_libraries (ZXingDPMDemo ZXing::ZXing ${OpenCV_LIBS})
        
        # Оптимизированная DPM-версия (на основе ScannerActivity.kt)
        add_executable (ZXingOpenCVDPMOptimized ZXingOpenCVDPMOptimized.cpp)
        target_include_directories (ZXingOpenCVDPMOptimized PRIVATE ${OpenCV_INCLUDE_DIRS})
        target_link_libraries (ZXingOpenCVDPMOptimized ZXing::ZXing ${OpenCV_LIBS})
    else ()
        message("INFO: OpenCV not found, skipping ZXingOpenCV example")
    endif()
endif()

add_executable (ZXingBarcodeFormat ZXingBarcodeFormat.cpp)
target_link_libraries (ZXingBarcodeFormat ZXing::ZXing)

# Копирование заголовков и документации DPM в директорию сборки для удобства
configure_file(DPMPreprocessing.h ${CMAKE_CURRENT_BINARY_DIR}/DPMPreprocessing.h COPYONLY)
configure_file(DPMPreprocessingOptimized.h ${CMAKE_CURRENT_BINARY_DIR}/DPMPreprocessingOptimized.h COPYONLY)
configure_file(DPMUtils.h ${CMAKE_CURRENT_BINARY_DIR}/DPMUtils.h COPYONLY)
configure_file(README_DPM.md ${CMAKE_CURRENT_BINARY_DIR}/README_DPM.md COPYONLY)
configure_file(QUICKSTART_DPM.md ${CMAKE_CURRENT_BINARY_DIR}/QUICKSTART_DPM.md COPYONLY)
configure_file(FILES_DPM.md ${CMAKE_CURRENT_BINARY_DIR}/FILES_DPM.md COPYONLY)
configure_file(OPTIMIZED_DPM.md ${CMAKE_CURRENT_BINARY_DIR}/OPTIMIZED_DPM.md COPYONLY)
