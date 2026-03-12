package com.tyazhmash.identtm.activities.scanner

import android.graphics.Bitmap
import com.google.zxing.Binarizer
import com.tyazhmash.identtm.services.CameraBridge.isDpm
import zxingcpp.BarcodeReader
import zxingcpp.BarcodeReader.*
import zxingcpp.BarcodeReader.Binarizer.*
import zxingcpp.BarcodeReader.Format.DATA_MATRIX
import zxingcpp.BarcodeReader.Format.NONE
import zxingcpp.BarcodeReader.Result

class ZxingCppDecoder(
  private val codeFormats: Set<Format> = mutableSetOf(NONE),
  private val readerBinarizer: BarcodeReader.Binarizer = LOCAL_AVERAGE
) {
  private val reader = BarcodeReader(
    options = Options().apply {
      formats = if (isDpm) mutableSetOf(DATA_MATRIX) else codeFormats
      binarizer = readerBinarizer
      tryHarder = true
      tryRotate = true
      tryInvert = true
      tryDownscale = true
      tryDenoise = true
      returnErrors = true
    }
  )

  /**
   * Декодирует код из Bitmap.
   * @param bitmap Входное изображение Android.
   * @return Результат декодирования или null.
   */
  fun read(bitmap: Bitmap): List<Result>? {
    val results = reader.read(bitmap)
    return results.ifEmpty { null }
  }
}