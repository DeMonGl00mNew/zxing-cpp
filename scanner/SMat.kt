package com.tyazhmash.identtm.activities.scanner

import android.graphics.Bitmap
import android.graphics.Bitmap.Config.ARGB_8888
import androidx.core.graphics.createBitmap
import org.opencv.android.Utils
import org.opencv.core.Core
import org.opencv.core.Core.convertScaleAbs
import org.opencv.core.Mat
import org.opencv.core.Rect
import org.opencv.core.Size
import org.opencv.imgproc.Imgproc.GaussianBlur
import org.opencv.imgproc.Imgproc.INTER_AREA
import org.opencv.imgproc.Imgproc.MORPH_RECT
import org.opencv.imgproc.Imgproc.getStructuringElement
import org.opencv.imgproc.Imgproc.morphologyEx
import org.opencv.imgproc.Imgproc.resize
import kotlin.math.max
import kotlin.math.min

class SMat: Mat {
  constructor() : super()
  constructor(mat: Mat) : super() {
    mat.copyTo(this)
  }

  companion object {
    fun sequenceToString(sequence: List<Step>): String {
      var result = ""
      sequence.forEach {
        result += "${it}_"
      }
      return result
    }
  }

  class Effect {
    companion object {
      const val NONE = -1
      const val ERODE = 0
      const val DILATE = 1
      const val OPEN = 2
      const val CLOSE = 3
      const val GRADIENT = 4
      const val TOPHAT = 5
      const val BLACKHAT = 6
      const val HITMISS = 7
      const val GAUSSIAN = 8
      const val SHRINK = 10
      const val CONTRAST = 11
    }
  }

  class Step(
    var effect: Int,
    var degree: Int
  ) {
    override fun toString(): String {
      return when (effect) {
        Effect.ERODE    -> "erode"
        Effect.DILATE   -> "dilate"
        Effect.OPEN     -> "open"
        Effect.CLOSE    -> "close"
        Effect.GRADIENT -> "gradient"
        Effect.TOPHAT   -> "tophat"
        Effect.BLACKHAT -> "blackhat"
        Effect.HITMISS  -> "hitmiss"
        Effect.GAUSSIAN -> "gaussian"
        Effect.SHRINK   -> "shrink"
        Effect.CONTRAST -> "contrast"
        else            -> "none"
      } + "_$degree"
    }
  }

  fun sequence(sequence: List<Step>): SMat {
    sequence.forEach {
      when (it.effect) {
        in 0..7    -> effect(it.effect, it.degree)
        Effect.GAUSSIAN  -> gaussian(it.degree)
        Effect.SHRINK    -> shrink(it.degree)
        Effect.CONTRAST  -> contrast(it.degree)
      }
    }
    return this
  }

  fun resize(width: Double, height: Double): SMat {
    resize(this, this, Size(width, height), INTER_AREA.toDouble())
    return this
  }

  fun crop(width: Double, height: Double): SMat {
    val srcWidth = this.width().toDouble()
    val srcHeight = this.height().toDouble()
    // Проверяем, что целевые размеры не превышают исходные
    val width = min(width, srcWidth)
    val height = min(height, srcHeight)
    // Вычисляем координаты центра
    val centerX = srcWidth / 2
    val centerY = srcHeight / 2
    // Вычисляем координаты ROI (Region of Interest)
    val roiX = max(0.0, centerX - width / 2).toInt()
    val roiY = max(0.0, centerY - height / 2).toInt()
    // Корректируем размеры, если выходим за границы
    val actualWidth = minOf(width, srcWidth - roiX).toInt()
    val actualHeight = minOf(height, srcHeight - roiY).toInt()
    // Создаем прямоугольник для вырезания
    val roi = Rect(roiX, roiY, actualWidth, actualHeight)
    SMat(Mat(this, roi)).copyTo(this)
    return this
  }

  fun shrink(shrink: Int): SMat {
    if (shrink > 1) {
      val height = this.height() / shrink.toDouble()
      val width = this.width() / shrink.toDouble()
      resize(width, height)
    }
    return this
  }

  fun gaussian(kernel: Int): SMat {
    GaussianBlur(this, this, Size(kernel.toDouble(), kernel.toDouble()), 0.0)
    return this
  }

  fun invert(): SMat {
    Core.bitwise_not(this, this)
    return this
  }

  fun effect(effect: Int, kernel: Int): SMat {
    val size = Size(kernel.toDouble(), kernel.toDouble())
    morphologyEx(this, this, effect, getStructuringElement(MORPH_RECT, size))
    return this
  }

  fun contrast(contrast: Int): SMat {
    convertScaleAbs(this, this, contrast / 10.0)
    return this
  }

  fun toBitmap(): Bitmap {
    val bitmap = createBitmap(this.width(), this.height(), ARGB_8888)
    Utils.matToBitmap(this, bitmap)
    return bitmap
  }
  override fun clone(): SMat {
    return SMat(super.clone())
  }
}