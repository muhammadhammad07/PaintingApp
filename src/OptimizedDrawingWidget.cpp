#include "OptimizedDrawingWidget.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QThread>
#include <QWheelEvent>
#include <QtMath>
#include <QBuffer>


// Helper function to blend colors
static QColor blendColors(const QColor &c1, const QColor &c2, float alpha) {
  return QColor(c1.red() * (1 - alpha) + c2.red() * alpha,
                c1.green() * (1 - alpha) + c2.green() * alpha,
                c1.blue() * (1 - alpha) + c2.blue() * alpha);
}

OptimizedDrawingWidget::OptimizedDrawingWidget(QWidget *parent)
    : QWidget(parent), m_isDrawing(false), m_modified(false),
      m_currentTool(Pen), m_currentColor(Qt::black), m_currentThickness(3),
      m_filled(false), m_zoom(1.0) {
  setFixedSize(800, 600);
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);
  setAttribute(Qt::WA_StaticContents);
  setAttribute(Qt::WA_OpaquePaintEvent);

  // Enable touch if available
  setAttribute(Qt::WA_AcceptTouchEvents);

    m_image = QImage(800, 600, QImage::Format_ARGB32);
    m_image.fill(Qt::white);
    
    // Draw something visible
    QPainter painter(&m_image);
    painter.setPen(Qt::blue);
    painter.drawRect(50, 50, 700, 500);
    painter.setPen(Qt::red);
    painter.drawText(200, 300, QStringLiteral("Optimized Drawing Widget"));
    painter.drawEllipse(100, 100, 200, 200);

  // Initialize optimization state
  m_optimization.dirtyRegionsEnabled = true;
  m_optimization.doubleBufferingEnabled = true;
  m_optimization.antialiasingEnabled = false;
  m_optimization.renderMode = Buffered;

  m_optimization.paintEventCount = 0;
  m_optimization.totalPixelsPainted = 0;
  m_optimization.lastPaintTime = 0;
  m_optimization.totalPaintTime = 0;
  m_optimization.maxPaintTime = 0;
  m_optimization.minPaintTime = std::numeric_limits<qint64>::max();

  m_optimization.frameTimer.start();

  initializeBuffers();
  updateStats();

  // Set cursor based on tool
  updateCursor();
}

OptimizedDrawingWidget::~OptimizedDrawingWidget() {
  // Clean up resources
  m_objects.clear();
  m_undoStack.clear();
  m_redoStack.clear();
}

// ==================== DRAWING OBJECT METHODS ====================

QRect OptimizedDrawingWidget::DrawingObject::boundingRect() const {
  if (points.isEmpty())
    return QRect();

  if (tool == Pen || tool == Eraser) {
    // For pen/eraser tool, calculate bounds of all points
    int minX = points.first().x();
    int minY = points.first().y();
    int maxX = points.first().x();
    int maxY = points.first().y();

    for (const QPoint &point : points) {
      minX = qMin(minX, point.x());
      minY = qMin(minY, point.y());
      maxX = qMax(maxX, point.x());
      maxY = qMax(maxY, point.y());
    }

    int margin = thickness * 2; // Larger margin for safety
    return QRect(minX - margin, minY - margin, (maxX - minX) + 2 * margin,
                 (maxY - minY) + 2 * margin);
  } else if (tool == Text) {
    // For text, estimate bounds
    QFont font;
    font.setPointSize(thickness);
    QFontMetrics fm(font);
    QRect textRect = fm.boundingRect(text);
    textRect.moveTo(points.first());
    return textRect.adjusted(-2, -2, 2, 2);
  } else {
    // For shapes, use the rectangle between start and end points
    if (points.size() < 2)
      return QRect();
    int margin = thickness + 2; // Extra margin for anti-aliasing
    return QRect(points.first(), points.last())
        .normalized()
        .adjusted(-margin, -margin, margin, margin);
  }
}

void OptimizedDrawingWidget::DrawingObject::draw(QPainter &painter,
                                                 bool antialiasing) const {
  if (points.isEmpty())
    return;

  painter.save();

  // Apply antialiasing if requested
  painter.setRenderHint(QPainter::Antialiasing, antialiasing);
  painter.setRenderHint(QPainter::TextAntialiasing, antialiasing);
  painter.setRenderHint(QPainter::SmoothPixmapTransform, antialiasing);

  // Set pen and brush
  QPen pen(color, thickness);
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  painter.setPen(pen);

  if (filled && tool != Pen && tool != Eraser && tool != Text) {
    painter.setBrush(color);
  } else {
    painter.setBrush(Qt::NoBrush);
  }

  // Handle eraser specially
  if (tool == Eraser) {
    QPen eraserPen(Qt::white, thickness);
    eraserPen.setCapStyle(Qt::RoundCap);
    eraserPen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(eraserPen);
  }

  // Draw based on tool type
  switch (tool) {
  case Pen:
  case Eraser:
    if (points.size() > 1) {
      // Draw polyline with smoothing
      if (points.size() == 2) {
        painter.drawLine(points.first(), points.last());
      } else {
        painter.drawPolyline(points.data(), points.size());
      }
    } else {
      painter.drawPoint(points.first());
    }
    break;

  case Line:
    if (points.size() == 2) {
      painter.drawLine(points.first(), points.last());
    }
    break;

  case Rectangle:
    if (points.size() == 2) {
      painter.drawRect(QRect(points.first(), points.last()));
    }
    break;

  case Ellipse:
    if (points.size() == 2) {
      painter.drawEllipse(QRect(points.first(), points.last()));
    }
    break;

  case Text:
    if (!text.isEmpty()) {
      QFont font = painter.font();
      font.setPointSize(thickness);
      painter.setFont(font);
      painter.setPen(color);
      painter.drawText(points.first(), text);
    }
    break;
  }

  painter.restore();
}

bool OptimizedDrawingWidget::DrawingObject::intersects(
    const QRect &rect) const {
  QRect objRect = boundingRect();
  return objRect.intersects(rect);
}

QJsonObject OptimizedDrawingWidget::DrawingObject::toJson() const {
  QJsonObject json;
  json[QStringLiteral("tool")] = static_cast<int>(tool);
  json[QStringLiteral("thickness")] = thickness;
  json[QStringLiteral("filled")] = filled;
  json[QStringLiteral("color")] = color.name(QColor::HexArgb);
  json[QStringLiteral("text")] = text;

  QJsonArray pointsArray;
  for (const QPoint &point : points) {
    QJsonObject pointObj;
    pointObj[QStringLiteral("x")] = point.x();
    pointObj[QStringLiteral("y")] = point.y();
    pointsArray.append(pointObj);
  }
  json[QStringLiteral("points")] = pointsArray;

  return json;
}

bool OptimizedDrawingWidget::DrawingObject::fromJson(const QJsonObject &json) {
  if (!json.contains(QStringLiteral("tool")) || !json.contains(QStringLiteral("points"))) {
    return false;
  }

  tool = static_cast<Tool>(json[QStringLiteral("tool")].toInt());
  thickness = json[QStringLiteral("thickness")].toInt();
  filled = json[QStringLiteral("filled")].toBool();
  color = QColor(json[QStringLiteral("color")].toString());
  text = json[QStringLiteral("text")].toString();

  points.clear();
  QJsonArray pointsArray = json[QStringLiteral("points")].toArray();
  for (const QJsonValue &pointVal : pointsArray) {
    QJsonObject pointObj = pointVal.toObject();
    points.append(QPoint(pointObj[QStringLiteral("x")].toInt(), pointObj[QStringLiteral("y")].toInt()));
  }

  return true;
}

// ==================== OPTIMIZATION METHODS ====================

void OptimizedDrawingWidget::initializeBuffers() {
  if (m_optimization.doubleBufferingEnabled) {
    // Create buffers with high DPI support
    qreal dpr = devicePixelRatio();
    QSize bufferSize = size() * dpr;

    m_optimization.permanentBuffer = QPixmap(bufferSize);
    m_optimization.tempBuffer = QPixmap(bufferSize);
    m_optimization.cacheBuffer = QPixmap(bufferSize);

    m_optimization.permanentBuffer.setDevicePixelRatio(dpr);
    m_optimization.tempBuffer.setDevicePixelRatio(dpr);
    m_optimization.cacheBuffer.setDevicePixelRatio(dpr);

    m_optimization.permanentBuffer.fill(Qt::white);
    m_optimization.tempBuffer.fill(Qt::transparent);
    m_optimization.cacheBuffer.fill(Qt::transparent);

    // Draw initial content on permanent buffer
    QPainter painter(&m_optimization.permanentBuffer);
    painter.setPen(QPen(Qt::lightGray, 1));

    // Draw grid if enabled
    if (m_settings.value(QStringLiteral("showGrid"), false).toBool()) {
      drawGrid(painter);
    }

    painter.drawText(10, 30, QStringLiteral("Optimized Drawing Application"));
    painter.drawText(
        10, 50,
        QStringLiteral("Toggle optimizations to see performance difference!"));
  }
}

void OptimizedDrawingWidget::updatePermanentBuffer() {
  if (!m_optimization.doubleBufferingEnabled)
    return;

  QPainter painter(&m_optimization.permanentBuffer);
  painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
  painter.drawPixmap(0, 0, m_optimization.tempBuffer);
  m_optimization.tempBuffer.fill(Qt::transparent);
}

void OptimizedDrawingWidget::updateCacheBuffer() {
  if (m_optimization.renderMode != Cached)
    return;

  // Recreate cache with all objects
  m_optimization.cacheBuffer.fill(Qt::transparent);
  QPainter painter(&m_optimization.cacheBuffer);
  painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                         QPainter::SmoothPixmapTransform);

  for (const DrawingObject &obj : m_objects) {
    obj.draw(painter, m_optimization.antialiasingEnabled);
  }
}

QRect OptimizedDrawingWidget::calculateDirtyRect(const QPoint &from,
                                                 const QPoint &to) const {
  if (!m_optimization.dirtyRegionsEnabled) {
    return rect();
  }

  int margin = m_currentThickness * 2 + 4; // Extra margin for safety

  if (m_currentTool == Pen || m_currentTool == Eraser) {
    // For pen/eraser, use line segment bounds
    return QRect(from, to).normalized().adjusted(-margin, -margin, margin,
                                                 margin);
  } else if (m_currentTool == Text) {
    // For text, estimate bounds
    QFont font;
    font.setPointSize(m_currentThickness);
    QFontMetrics fm(font);
    QRect textRect = fm.boundingRect(m_currentText);
    textRect.moveTo(from);
    return textRect.adjusted(-margin, -margin, margin, margin);
  } else {
    // For shapes, use the entire shape bounds
    if (m_currentObject.points.size() >= 1) {
      QRect shapeRect(m_currentObject.points.first(), to);
      return shapeRect.normalized().adjusted(-margin, -margin, margin, margin);
    }
  }

  return QRect(from, to).normalized().adjusted(-margin, -margin, margin,
                                               margin);
}

void OptimizedDrawingWidget::optimizedUpdate(const QRect &dirtyRect) {
  if (m_optimization.dirtyRegionsEnabled && dirtyRect.isValid()) {
    // Convert to device coordinates for high DPI
    qreal dpr = devicePixelRatio();
    QRect deviceRect(dirtyRect.topLeft() * dpr, dirtyRect.size() * dpr);
    update(dirtyRect);
  } else {
    update();
  }
}

// ==================== DRAWING METHODS ====================

void OptimizedDrawingWidget::drawToTempBuffer() {
  if (!m_optimization.doubleBufferingEnabled)
    return;

  QPainter painter(&m_optimization.tempBuffer);
  painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
  painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

  m_currentObject.draw(painter, m_optimization.antialiasingEnabled);
}

void OptimizedDrawingWidget::pushUndoState() {
  // Limit undo stack size
  const int maxUndoSteps = m_settings.value(QStringLiteral("undoSteps"), 100).toInt();
  if (m_undoStack.size() >= maxUndoSteps) {
    m_undoStack.removeFirst();
  }

  m_undoStack.push(m_objects);
  m_redoStack.clear();

  emit canUndoChanged(true);
  emit canRedoChanged(false);
}

void OptimizedDrawingWidget::setModified(bool modified) {
    if (m_modified != modified) {
        m_modified = modified;
        emit OptimizedDrawingWidget::modified(modified); 
    }
}

void OptimizedDrawingWidget::drawGrid(QPainter &painter) {
  if (!m_settings.value(QStringLiteral("showGrid"), false).toBool())
    return;

  painter.save();
  painter.setPen(QPen(QColor(220, 220, 220), 1, Qt::DotLine));

  int gridSize = m_settings.value(QStringLiteral("gridSize"), 20).toInt();

  // Draw vertical lines
  for (int x = 0; x < width(); x += gridSize) {
    painter.drawLine(x, 0, x, height());
  }

  // Draw horizontal lines
  for (int y = 0; y < height(); y += gridSize) {
    painter.drawLine(0, y, width(), y);
  }

  painter.restore();
}

void OptimizedDrawingWidget::drawDebugInfo(QPainter &painter,
                                           const QPaintEvent *event) {
  if (!m_settings.value(QStringLiteral("showDebugInfo"), false).toBool())
    return;

  painter.save();
  painter.setPen(Qt::darkGray);
  QFont font = painter.font();
  font.setPointSize(8);
  painter.setFont(font);

  // Draw optimization status
  QString status =
      QString(QStringLiteral("DR: %1 | DB: %2 | AA: %3 | Mode: %4 | Zoom: %5x"))
          .arg(m_optimization.dirtyRegionsEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
          .arg(m_optimization.doubleBufferingEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
          .arg(m_optimization.antialiasingEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
          .arg(m_optimization.renderMode == Immediate  ? QStringLiteral("Imm")
               : m_optimization.renderMode == Buffered ? QStringLiteral("Buf")
                                                       : QStringLiteral("Cache"))
          .arg(m_zoom, 0, 'f', 1);
  painter.drawText(10, height() - 80, status);

  // Draw performance stats
 QString stats = QStringLiteral(
    "Objects: %1 | Paint Events: %2 | Avg: %3µs | FPS: %4")
    .arg(m_objects.size())
    .arg(m_optimization.paintEventCount)
    .arg(m_optimization.paintEventCount > 0
             ? static_cast<qlonglong>(m_optimization.totalPaintTime /
                                      m_optimization.paintEventCount)
             : 0LL)
    .arg(m_optimization.lastPaintTime > 0
             ? QString::number(1000000.0 / m_optimization.lastPaintTime, 'f', 1)
             : QStringLiteral("0.0"));

   painter.drawText(10, height() - 60, stats);

  // Draw memory usage (estimated)
  qint64 estimatedMemory = m_objects.size() * sizeof(DrawingObject);
  QString memory = QString(QStringLiteral("Memory: %1 KB | Undo: %2 | Redo: %3"))
                       .arg(estimatedMemory / 1024)
                       .arg(m_undoStack.size())
                       .arg(m_redoStack.size());
  painter.drawText(10, height() - 40, memory);

  // Draw current tool info
  QString toolInfo = QString(QStringLiteral("Tool: %1 | Color: %2 | Size: %3 | Fill: %4"))
                         .arg(m_currentTool == Pen         ? QStringLiteral("Pen")
                              : m_currentTool == Line      ? QStringLiteral("Line")
                              : m_currentTool == Rectangle ? QStringLiteral("Rectangle")
                              : m_currentTool == Ellipse   ? QStringLiteral("Ellipse")
                              : m_currentTool == Eraser    ? QStringLiteral("Eraser")
                                                           : QStringLiteral("Text"))
                         .arg(m_currentColor.name())
                         .arg(m_currentThickness)
                         .arg(m_filled ? QStringLiteral("Yes") : QStringLiteral("No"));
  painter.drawText(10, height() - 20, toolInfo);

  // Visualize dirty regions (debug)
  if (m_settings.value(QStringLiteral("showDirtyRegions"), false).toBool() &&
      m_optimization.dirtyRegionsEnabled) {
    painter.setPen(QPen(QColor(0, 255, 0, 100), 1, Qt::DashLine));
    for (const QRect &dirtyRect : event->region()) {
      painter.drawRect(dirtyRect);
    }
  }

  painter.restore();
}

void OptimizedDrawingWidget::applyZoom(QPainter &painter) {
  if (m_zoom != 1.0) {
    painter.translate(width() / 2, height() / 2);
    painter.scale(m_zoom, m_zoom);
    painter.translate(-width() / 2, -height() / 2);
  }
}

void OptimizedDrawingWidget::trackPerformance(qint64 paintTime) {
  m_optimization.totalPaintTime += paintTime;
  m_optimization.maxPaintTime = qMax(m_optimization.maxPaintTime, paintTime);
  m_optimization.minPaintTime = qMin(m_optimization.minPaintTime, paintTime);

  // Emit performance stats every 10 paint events
  if (m_optimization.paintEventCount % 10 == 0) {
    qint64 avgTime =
        m_optimization.paintEventCount > 0
            ? m_optimization.totalPaintTime / m_optimization.paintEventCount
            : 0;
    emit performanceStats(avgTime, m_optimization.paintEventCount);
  }
}

// ==================== EVENT HANDLERS ====================

void OptimizedDrawingWidget::paintEvent(QPaintEvent *event) {
  m_optimization.frameTimer.restart();
  m_optimization.paintEventCount++;

  // Calculate pixels being repainted for stats
  if (event->region().isEmpty()) {
    m_optimization.totalPixelsPainted += width() * height();
  } else {
    for (const QRect &rect : event->region()) {
      m_optimization.totalPixelsPainted += rect.width() * rect.height();
    }
  }

  QPainter painter(this);

  if (!m_image.isNull()) {
        painter.drawImage(0, 0, m_image);
    } else {
        // Draw a placeholder
        painter.fillRect(rect(), Qt::white);
        painter.setPen(Qt::black);
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No drawing loaded"));
    }

  painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                         QPainter::SmoothPixmapTransform);

  // Apply zoom transformation
  applyZoom(painter);

  if (m_optimization.renderMode == Cached &&
      m_optimization.doubleBufferingEnabled) {
    // ========== CACHED MODE ==========
    painter.drawPixmap(0, 0, m_optimization.cacheBuffer);
    if (m_isDrawing) {
      painter.drawPixmap(0, 0, m_optimization.tempBuffer);
    }

  } else if (m_optimization.doubleBufferingEnabled) {
    // ========== BUFFERED MODE ==========
    painter.drawPixmap(0, 0, m_optimization.permanentBuffer);
    if (m_isDrawing) {
      painter.drawPixmap(0, 0, m_optimization.tempBuffer);
    }

  } else {
    // ========== IMMEDIATE MODE ==========
    // Fill background - only dirty regions if optimization enabled
    if (m_optimization.dirtyRegionsEnabled && !event->region().isEmpty()) {
      for (const QRect &dirtyRect : event->region()) {
        painter.fillRect(dirtyRect, Qt::white);
      }
    } else {
      painter.fillRect(rect(), Qt::white);
    }

    // Draw grid
    if (m_settings.value(QStringLiteral("showGrid"), false).toBool()) {
      drawGrid(painter);
    }

    // Draw all permanent objects
    for (const DrawingObject &obj : m_objects) {
      obj.draw(painter, m_optimization.antialiasingEnabled);
    }

    // Draw current object if drawing
    if (m_isDrawing) {
      m_currentObject.draw(painter, m_optimization.antialiasingEnabled);
    }

    // Draw instructions
    painter.setPen(Qt::lightGray);
    painter.drawText(10, 30, QStringLiteral("Optimized Drawing Application"));
    painter.drawText(10, 50,
                     QStringLiteral("Toggle optimizations to see performance difference!"));
  }

  // Draw debug information (on top of everything)
  if (m_settings.value(QStringLiteral("showDebugInfo"), true).toBool()) {
    drawDebugInfo(painter, event);
  }

  m_optimization.lastPaintTime =
      m_optimization.frameTimer.nsecsElapsed() / 1000;
  trackPerformance(m_optimization.lastPaintTime);
  qDebug() << "Paint time (µs):" << m_optimization.lastPaintTime;
}

void OptimizedDrawingWidget::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    m_isDrawing = true;

    // Convert coordinates for zoom
    QPoint pos = event->pos();
    if (m_zoom != 1.0) {
      QPointF center(width() / 2.0, height() / 2.0);
      QPointF offset = (pos - center) / m_zoom;
      pos = (center + offset).toPoint();
    }

    // Setup current object
    m_currentObject.tool = m_currentTool;
    m_currentObject.points.clear();
    m_currentObject.points.append(pos);
    m_currentObject.color =
        m_currentTool == Eraser ? Qt::white : m_currentColor;
    m_currentObject.thickness = m_currentThickness;
    m_currentObject.filled = m_filled;
    m_currentObject.text = m_currentText;

    // Reset dirty rect tracking
    m_optimization.currentDirtyRect = QRect();

    if (m_currentTool == Pen || m_currentTool == Eraser) {
      // For pen/eraser tool, start with permanent storage
      pushUndoState();
      m_objects.append(m_currentObject);
      setModified(true);
    }

    optimizedUpdate(calculateDirtyRect(pos, pos));
  }
}

void OptimizedDrawingWidget::mouseMoveEvent(QMouseEvent *event) {
  if (m_isDrawing) {
    // Convert coordinates for zoom
    QPoint currentPos = event->pos();
    if (m_zoom != 1.0) {
      QPointF center(width() / 2.0, height() / 2.0);
      QPointF offset = (currentPos - center) / m_zoom;
      currentPos = (center + offset).toPoint();
    }

    // Update current object
    if (m_currentTool == Pen || m_currentTool == Eraser) {
      // For pen/eraser, continuously add points
      m_currentObject.points.append(currentPos);
      m_objects.last() = m_currentObject; // Update last object
    } else {
      // For shapes, update end point
      if (m_currentObject.points.size() == 1) {
        m_currentObject.points.append(currentPos);
      } else {
        m_currentObject.points[1] = currentPos;
      }
    }

    // Calculate dirty region
    QPoint lastPoint =
        m_currentObject.points.size() > 1
            ? m_currentObject.points[m_currentObject.points.size() - 2]
            : m_currentObject.points.first();
    QRect dirtyRect = calculateDirtyRect(lastPoint, currentPos);

    // Update dirty region tracking
    m_optimization.currentDirtyRect =
        m_optimization.currentDirtyRect.united(dirtyRect);

    // Update buffers if double buffering enabled
    if (m_optimization.doubleBufferingEnabled) {
      if (m_optimization.renderMode == Cached) {
        // Update cache
        QPainter painter(&m_optimization.cacheBuffer);
        painter.setRenderHints(QPainter::Antialiasing |
                               QPainter::TextAntialiasing);
        m_currentObject.draw(painter, m_optimization.antialiasingEnabled);
      } else {
        // Update temp buffer
        drawToTempBuffer();
      }
    }

    optimizedUpdate(m_optimization.currentDirtyRect);
  }
}

void OptimizedDrawingWidget::mouseReleaseEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton && m_isDrawing) {
    m_isDrawing = false;

    // Final update
    if (m_currentTool != Pen && m_currentTool != Eraser) {
      // For shapes, add to permanent storage on release
      if (m_currentObject.points.size() == 2 ||
          (m_currentTool == Text && !m_currentText.isEmpty())) {
        pushUndoState();
        m_objects.append(m_currentObject);
        setModified(true);
      }
    }

    // Update permanent buffer if double buffering
    if (m_optimization.doubleBufferingEnabled) {
      if (m_optimization.renderMode == Cached) {
        updateCacheBuffer();
      } else {
        updatePermanentBuffer();
      }
    }

    // Final update to clean up
    optimizedUpdate(m_optimization.currentDirtyRect);

    updateStats();
  }
}

void OptimizedDrawingWidget::wheelEvent(QWheelEvent *event) {
  if (event->modifiers() & Qt::ControlModifier) {
    // Zoom with Ctrl+Wheel
    qreal zoomFactor = 1.0;
    if (event->angleDelta().y() > 0) {
      zoomFactor = 1.2;
    } else {
      zoomFactor = 1.0 / 1.2;
    }

    m_zoom *= zoomFactor;
    m_zoom = qBound(0.1, m_zoom, 10.0); // Limit zoom between 0.1x and 10x

    emit statsUpdated(QString(QStringLiteral("Zoom: %1x")).arg(m_zoom, 0, 'f', 1));
    update();

    event->accept();
  } else {
    event->ignore();
  }
}

void OptimizedDrawingWidget::resizeEvent(QResizeEvent *event) {
  if (m_optimization.doubleBufferingEnabled) {
    // Recreate buffers with new size
    qreal dpr = devicePixelRatio();
    QSize newSize = event->size() * dpr;

    QPixmap newPermBuffer(newSize);
    QPixmap newTempBuffer(newSize);
    QPixmap newCacheBuffer(newSize);

    newPermBuffer.setDevicePixelRatio(dpr);
    newTempBuffer.setDevicePixelRatio(dpr);
    newCacheBuffer.setDevicePixelRatio(dpr);

    newPermBuffer.fill(Qt::white);
    newTempBuffer.fill(Qt::transparent);
    newCacheBuffer.fill(Qt::transparent);

    // Copy old content if possible
    if (!m_optimization.permanentBuffer.isNull()) {
      QPainter painter(&newPermBuffer);
      painter.drawPixmap(0, 0, m_optimization.permanentBuffer);

      if (m_optimization.renderMode == Cached &&
          !m_optimization.cacheBuffer.isNull()) {
        QPainter cachePainter(&newCacheBuffer);
        cachePainter.drawPixmap(0, 0, m_optimization.cacheBuffer);
      }
    }

    m_optimization.permanentBuffer = newPermBuffer;
    m_optimization.tempBuffer = newTempBuffer;
    m_optimization.cacheBuffer = newCacheBuffer;
  }

  QWidget::resizeEvent(event);
}

void OptimizedDrawingWidget::keyPressEvent(QKeyEvent *event) {
  switch (event->key()) {
  case Qt::Key_Delete:
  case Qt::Key_Backspace:
    if (!m_objects.isEmpty()) {
      pushUndoState();
      m_objects.removeLast();
      setModified(true);
      update();
      updateStats();
    }
    event->accept();
    break;

  case Qt::Key_Z:
    if (event->modifiers() & Qt::ControlModifier) {
      if (event->modifiers() & Qt::ShiftModifier) {
        redo();
      } else {
        undo();
      }
      event->accept();
    }
    break;

  case Qt::Key_Y:
    if (event->modifiers() & Qt::ControlModifier) {
      redo();
      event->accept();
    }
    break;

  default:
    QWidget::keyPressEvent(event);
  }
}

// ==================== PUBLIC API METHODS ====================

void OptimizedDrawingWidget::setTool(Tool tool) {
  if (m_currentTool != tool) {
    m_currentTool = tool;
    updateCursor();
    updateStats();
    emit toolChanged(tool);
  }
}

void OptimizedDrawingWidget::setColor(const QColor &color) {
  if (m_currentColor != color) {
    m_currentColor = color;
    updateStats();
    emit colorChanged(color);
  }
}

void OptimizedDrawingWidget::setThickness(int thickness) {
  if (m_currentThickness != thickness) {
    m_currentThickness = qBound(1, thickness, 100);
    updateStats();
    emit thicknessChanged(m_currentThickness);
  }
}

void OptimizedDrawingWidget::setFillEnabled(bool enabled) {
  m_filled = enabled;
}

void OptimizedDrawingWidget::setText(const QString &text) {
  m_currentText = text;
}

void OptimizedDrawingWidget::setDirtyRegionsEnabled(bool enabled) {
  if (m_optimization.dirtyRegionsEnabled != enabled) {
    m_optimization.dirtyRegionsEnabled = enabled;
    updateStats();
  }
}

void OptimizedDrawingWidget::setDoubleBufferingEnabled(bool enabled) {
  if (m_optimization.doubleBufferingEnabled != enabled) {
    m_optimization.doubleBufferingEnabled = enabled;
    if (enabled) {
      initializeBuffers();
    }
    updateStats();
  }
}

void OptimizedDrawingWidget::setAntialiasingEnabled(bool enabled) {
  if (m_optimization.antialiasingEnabled != enabled) {
    m_optimization.antialiasingEnabled = enabled;
    if (m_optimization.renderMode == Cached) {
      updateCacheBuffer();
    }
    updateStats();
  }
}

void OptimizedDrawingWidget::setRenderMode(RenderMode mode) {
  if (m_optimization.renderMode != mode) {
    m_optimization.renderMode = mode;
    if (mode == Cached) {
      updateCacheBuffer();
    }
    updateStats();
  }
}

void OptimizedDrawingWidget::setZoom(qreal zoom) {
  m_zoom = qBound(0.1, zoom, 10.0);
  update();
  updateStats();
}

bool OptimizedDrawingWidget::saveToFile(const QString &filename)
{
    if (m_image.isNull()) {
        qDebug() << "No image to save";
        return false;
    }
    
    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly)) {
        qDebug() << "Cannot open file for writing:" << filename;
        return false;
    }

    // Save as PNG data inside JSON (base64 encoded)
    QByteArray imageData;
    QBuffer buffer(&imageData);
    buffer.open(QIODevice::WriteOnly);
    m_image.save(&buffer, "PNG");
    
    QJsonObject root;
    root[QStringLiteral("version")] = QStringLiteral("1.0");
    root[QStringLiteral("width")] = m_image.width();
    root[QStringLiteral("height")] = m_image.height();
    root[QStringLiteral("imageData")] =QString::fromLatin1(imageData.toBase64());

    
    QJsonDocument doc(root);
    file.write(doc.toJson());
    file.close();
    
    qDebug() << "File saved with image data, size:" << m_image.size();
    return true;
}

bool OptimizedDrawingWidget::loadFromFile(const QString &filename)
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Cannot open file for reading:" << filename;
        return false;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject()) {
        qDebug() << "Invalid JSON file:" << filename;
        return false;
    }
    
    QJsonObject root = doc.object();
    
    if (!root.contains(QStringLiteral("version"))) {
        qDebug() << "File missing version information";
        return false;
    }
    
    QString version = root[QStringLiteral("version")].toString();
    if (version != QStringLiteral("1.0")) {
        qDebug() << "Unsupported file version:" << version;
        return false;
    }
    
    // Load image data if available
    if (root.contains(QStringLiteral("imageData"))) {
        QString base64Data = root[QStringLiteral("imageData")].toString();
        QByteArray imageData = QByteArray::fromBase64(base64Data.toUtf8());
        
        m_image.loadFromData(imageData, "PNG");
        qDebug() << "Image loaded from file, size:" << m_image.size();
    } else {
        // Create blank image with dimensions from file
        int fileWidth = root[QStringLiteral("width")].toInt();
        int fileHeight = root[QStringLiteral("height")].toInt();
        
        m_image = QImage(fileWidth, fileHeight, QImage::Format_ARGB32);
        m_image.fill(Qt::white);
        qDebug() << "Created blank image, size:" << m_image.size();
    }
    
    update();
    emit modified(false);
    
    return true;
}

bool OptimizedDrawingWidget::exportToImage(const QString &filename,
                                           const char *format) {
  QPixmap pixmap(size());
  pixmap.fill(Qt::white);

  QPainter painter(&pixmap);
  painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

  // Draw all objects
  for (const DrawingObject &obj : m_objects) {
    obj.draw(painter, true);
  }

  return pixmap.save(filename, format);
}

void OptimizedDrawingWidget::clear() {
  if (m_objects.isEmpty())
    return;

  pushUndoState();
  m_objects.clear();

  if (m_optimization.doubleBufferingEnabled) {
    if (m_optimization.renderMode == Cached) {
      m_optimization.cacheBuffer.fill(Qt::transparent);
    } else {
      initializeBuffers();
    }
  }

  setModified(true);
  update();
  updateStats();
}

void OptimizedDrawingWidget::undo() {
  if (m_undoStack.isEmpty())
    return;

  m_redoStack.push(m_objects);
  m_objects = m_undoStack.pop();

  if (m_optimization.renderMode == Cached) {
    updateCacheBuffer();
  } else if (m_optimization.doubleBufferingEnabled) {
    // Redraw permanent buffer
    m_optimization.permanentBuffer.fill(Qt::white);
    QPainter painter(&m_optimization.permanentBuffer);
    for (const DrawingObject &obj : m_objects) {
      obj.draw(painter, m_optimization.antialiasingEnabled);
    }
  }

  setModified(true);
  update();
  updateStats();

  emit canUndoChanged(!m_undoStack.isEmpty());
  emit canRedoChanged(!m_redoStack.isEmpty());
}

void OptimizedDrawingWidget::redo() {
  if (m_redoStack.isEmpty())
    return;

  m_undoStack.push(m_objects);
  m_objects = m_redoStack.pop();

  if (m_optimization.renderMode == Cached) {
    updateCacheBuffer();
  } else if (m_optimization.doubleBufferingEnabled) {
    // Redraw permanent buffer
    m_optimization.permanentBuffer.fill(Qt::white);
    QPainter painter(&m_optimization.permanentBuffer);
    for (const DrawingObject &obj : m_objects) {
      obj.draw(painter, m_optimization.antialiasingEnabled);
    }
  }

  setModified(true);
  update();
  updateStats();

  emit canUndoChanged(!m_undoStack.isEmpty());
  emit canRedoChanged(!m_redoStack.isEmpty());
}

void OptimizedDrawingWidget::copyToClipboard() {
  QPixmap pixmap = toPixmap();
  QApplication::clipboard()->setPixmap(pixmap);
}

void OptimizedDrawingWidget::pasteFromClipboard() {
  const QMimeData *mimeData = QApplication::clipboard()->mimeData();
  if (mimeData->hasImage()) {
    QImage image = qvariant_cast<QImage>(mimeData->imageData());
    if (!image.isNull()) {
      // Handle image paste - could create a new drawing object
      QMessageBox::information(nullptr, QStringLiteral("Paste"),
                               QStringLiteral("Image paste would be implemented here"));
    }
  }
}

QPixmap OptimizedDrawingWidget::toPixmap() const {
  QPixmap pixmap(size());
  pixmap.fill(Qt::white);

  QPainter painter(&pixmap);
  painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

  for (const DrawingObject &obj : m_objects) {
    obj.draw(painter, true);
  }

  return pixmap;
}

QJsonObject OptimizedDrawingWidget::toJson() const {
  QJsonObject root;
  root[QStringLiteral("version")] = QStringLiteral("1.0");
  root[QStringLiteral("width")] = width();
  root[QStringLiteral("height")] = height();

  QJsonArray objectsArray;
  for (const DrawingObject &obj : m_objects) {
    objectsArray.append(obj.toJson());
  }
  root[QStringLiteral("objects")] = objectsArray;

  return root;
}

bool OptimizedDrawingWidget::fromJson(const QJsonObject &json) {
  if (!json.contains(QStringLiteral("objects"))) {
    return false;
  }

  pushUndoState();
  m_objects.clear();

  QJsonArray objectsArray = json[QStringLiteral("objects")].toArray();
  for (const QJsonValue &objVal : objectsArray) {
    DrawingObject obj;
    if (obj.fromJson(objVal.toObject())) {
      m_objects.append(obj);
    }
  }

  if (m_optimization.renderMode == Cached) {
    updateCacheBuffer();
  }

  setModified(true);
  update();
  updateStats();

  return true;
}

void OptimizedDrawingWidget::updateStats() {
  QString stats =
      QString(QStringLiteral("Objects: %1 | Tool: %2 | Zoom: %3x | DR: %4 | DB: %5 | AA: %6"))
          .arg(m_objects.size())
          .arg(m_currentTool == Pen         ? QStringLiteral("Pen")
               : m_currentTool == Line      ? QStringLiteral("Line")
               : m_currentTool == Rectangle ? QStringLiteral("Rectangle")
               : m_currentTool == Ellipse   ? QStringLiteral("Ellipse")
               : m_currentTool == Eraser    ? QStringLiteral("Eraser")
                                            : QStringLiteral("Text"))
          .arg(m_zoom, 0, 'f', 1)
          .arg(m_optimization.dirtyRegionsEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
          .arg(m_optimization.doubleBufferingEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
          .arg(m_optimization.antialiasingEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"));

  emit statsUpdated(stats);
}

void OptimizedDrawingWidget::updateCursor() {
  QCursor cursor;

  switch (m_currentTool) {
  case Pen:
    cursor = QCursor(QPixmap(QStringLiteral(":/icons/pen_cursor.png")), 0, 32);
    break;
  case Line:
    cursor = QCursor(Qt::CrossCursor);
    break;
  case Rectangle:
  case Ellipse:
    cursor = QCursor(Qt::CrossCursor);
    break;
  case Eraser: {
    QPixmap eraserPixmap(32, 32);
    eraserPixmap.fill(Qt::transparent);
    QPainter p(&eraserPixmap);
    p.setPen(Qt::black);
    p.setBrush(Qt::white);
    p.drawEllipse(0, 0, 31, 31);
    cursor = QCursor(eraserPixmap, 15, 15);
    break;
    }
    case Text: {
    cursor = QCursor(Qt::IBeamCursor);
    break;
    }
  }

  setCursor(cursor);
}