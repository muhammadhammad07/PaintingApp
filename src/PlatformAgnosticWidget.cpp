#include "PlatformAgnosticWidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QTabletEvent>
#include <QFile>
#include <QDataStream>
#include <QDateTime>
#include <QDebug>
#include <QRandomGenerator>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QConicalGradient>
#include <QtMath>
#include <QPainterPath>

#if QT_CONFIG(gestures)
#include <QGesture>
#include <QGestureEvent>
#include <QPinchGesture>
#endif

PlatformAgnosticWidget::PlatformAgnosticWidget(QWidget *parent)
    : QWidget(parent)
    , m_currentColor(Qt::red)
    , m_isDrawing(false)
    , m_animationEnabled(false)
    , m_pointSize(10)
    , m_zoom(1.0)
    , m_panOffset(0, 0)
{
    setMinimumSize(300, 250);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    setAttribute(Qt::WA_AcceptTouchEvents);
    
    // Enable gestures
// #if QT_CONFIG(gestures)
//     grabGesture(Qt::PinchGesture);
//     grabGesture(Qt::PanGesture);
// #endif
    
    // Initialize colors
    initializeColors();
    
    // Setup animation timer
    m_animationTimer = new QTimer(this);
    m_animationTimer->setInterval(16); // ~60 FPS
    connect(m_animationTimer, &QTimer::timeout, this, &PlatformAgnosticWidget::animatePoints);
    
    // Set background
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(240, 240, 240));
    setPalette(pal);
    
    // Add some initial points
    for (int i = 0; i < 5; ++i) {
        int x = QRandomGenerator::global()->bounded(width());
        int y = QRandomGenerator::global()->bounded(height());
        addPoint(QPoint(x, y));
    }
}

PlatformAgnosticWidget::~PlatformAgnosticWidget()
{
    m_animationTimer->stop();
}

void PlatformAgnosticWidget::initializeColors()
{
    // Predefined color palette
    m_currentColor = QColor::fromHsv(QRandomGenerator::global()->bounded(360), 255, 255);
}

QColor PlatformAgnosticWidget::getRandomColor() const
{
    return QColor::fromHsv(QRandomGenerator::global()->bounded(360), 
                           QRandomGenerator::global()->bounded(150, 255),
                           QRandomGenerator::global()->bounded(150, 255));
}

void PlatformAgnosticWidget::addPoint(const QPoint &pos, qreal pressure)
{
    PointData point;
    point.position = QPointF(pos);
    point.color = m_currentColor;
    point.size = m_pointSize * pressure;
    point.opacity = 1.0;
    point.velocityX = QRandomGenerator::global()->bounded(-1, 1);
    point.velocityY = QRandomGenerator::global()->bounded(-1, 1);
    point.life = 1.0;
    
    m_points.append(point);
    
    // Add to trail for smooth drawing
    m_trailPoints.append(QPointF(pos));
    if (m_trailPoints.size() > 100) {
        m_trailPoints.removeFirst();
    }
    
    emit pointAdded(pos);
    emit pointCountChanged(m_points.size());
    
    // Change color for next point
    m_currentColor = getRandomColor();
    
    update();
}

void PlatformAgnosticWidget::clearPoints()
{
    m_points.clear();
    m_trailPoints.clear();
    emit pointCountChanged(0);
    update();
}

void PlatformAgnosticWidget::setPointSize(int size)
{
    m_pointSize = qBound(1, size, 100);
}

void PlatformAgnosticWidget::setAnimationEnabled(bool enabled)
{
    m_animationEnabled = enabled;
    if (enabled) {
        m_animationTimer->start();
    } else {
        m_animationTimer->stop();
    }
}

void PlatformAgnosticWidget::savePoints(const QString &filename)
{
    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "Cannot save points to" << filename;
        return;
    }
    
    QDataStream stream(&file);
    stream.setVersion(QDataStream::Qt_6_0);
    
    stream << m_points.size();
    for (const PointData &point : m_points) {
        stream << point.position << point.color << point.size;
    }
    
    file.close();
}

void PlatformAgnosticWidget::loadPoints(const QString &filename)
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot load points from" << filename;
        return;
    }
    
    QDataStream stream(&file);
    stream.setVersion(QDataStream::Qt_6_0);
    
    int count;
    stream >> count;
    
    m_points.clear();
    for (int i = 0; i < count; ++i) {
        PointData point;
        stream >> point.position >> point.color >> point.size;
        point.opacity = 1.0;
        point.velocityX = 0;
        point.velocityY = 0;
        point.life = 1.0;
        m_points.append(point);
    }
    
    file.close();
    emit pointCountChanged(m_points.size());
    update();
}

void PlatformAgnosticWidget::animatePoints()
{
    if (!m_animationEnabled || m_points.isEmpty()) return;
    
    bool updated = false;
    
    // Animate existing points
    for (PointData &point : m_points) {
        // Apply gravity-like force
        point.velocityY += 0.05;
        
        // Apply velocity
        point.position.rx() += point.velocityX;
        point.position.ry() += point.velocityY;
        
        // Bounce off walls
        if (point.position.x() < 0 || point.position.x() > width()) {
            point.velocityX = -point.velocityX * 0.8;
            point.position.setX(qBound(0.0, point.position.x(), (double)width()));
        }
        if (point.position.y() < 0 || point.position.y() > height()) {
            point.velocityY = -point.velocityY * 0.8;
            point.position.setY(qBound(0.0, point.position.y(), (double)height()));
        }
        
        // Fade out slowly
        point.life -= 0.001;
        if (point.life < 0.1) {
            point.life = 1.0;
            point.color = getRandomColor();
        }
        
        point.opacity = point.life;
        
        updated = true;
    }
    
    // Remove dead points
    m_points.erase(std::remove_if(m_points.begin(), m_points.end(),
        [](const PointData &point) { return point.opacity <= 0.0; }),
        m_points.end());
    
    if (updated) {
        update();
    }
}

// void PlatformAgnosticWidget::updateAnimation()
// {
//     // This method can be called from external to force animation update
//     if (m_animationEnabled) {
//         animatePoints();
//     }
// }

void PlatformAgnosticWidget::drawGrid(QPainter &painter)
{
    painter.save();
    painter.setPen(QPen(QColor(220, 220, 220), 1, Qt::DotLine));
    
    int gridSize = 20;
    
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

void PlatformAgnosticWidget::drawInfoText(QPainter &painter)
{
    painter.save();
    
    // Draw title with shadow
    QFont titleFont = painter.font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    
    painter.setPen(Qt::darkGray);
    painter.drawText(11, 31, QStringLiteral("Platform Agnostic Drawing"));
    painter.setPen(Qt::white);
    painter.drawText(10, 30, QStringLiteral("Platform Agnostic Drawing"));
    
    // Draw instructions
    QFont normalFont = painter.font();
    normalFont.setPointSize(10);
    painter.setFont(normalFont);
    
    painter.setPen(Qt::darkGray);
    QString instructions = QStringLiteral(
        "Click to add points | %1 points total\n"
        "Scroll to zoom | Drag to pan\n"
        "Animation: %2 | Size: %3"
    ).arg(m_points.size())
     .arg(m_animationEnabled ? "ON" : "OFF")
     .arg(m_pointSize);
    
    painter.drawText(10, 60, instructions);
    
    // Draw transformation info
    if (m_zoom != 1.0 || !m_panOffset.isNull()) {
        QString transformInfo = QStringLiteral("Zoom: %1x | Pan: (%2, %3)")
                                   .arg(m_zoom, 0, 'f', 2)
                                   .arg(m_panOffset.x(), 0, 'f', 0)
                                   .arg(m_panOffset.y(), 0, 'f', 0);
        painter.drawText(10, height() - 10, transformInfo);
    }
    
    painter.restore();
}

void PlatformAgnosticWidget::applyTransformations(QPainter &painter)
{
    if (m_zoom != 1.0 || !m_panOffset.isNull()) {
        painter.translate(width() / 2, height() / 2);
        painter.scale(m_zoom, m_zoom);
        painter.translate(-width() / 2 + m_panOffset.x(), 
                         -height() / 2 + m_panOffset.y());
    }
}

void PlatformAgnosticWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | 
                          QPainter::SmoothPixmapTransform);
    
    // Fill background
    painter.fillRect(rect(), palette().window());
    
    // Apply transformations (zoom/pan)
    applyTransformations(painter);
    
    // Draw grid
    drawGrid(painter);
    
    // Draw trail
    if (m_trailPoints.size() > 1) {
        painter.save();
        QPen trailPen(QColor(0, 150, 255, 100), 2);
        trailPen.setCapStyle(Qt::RoundCap);
        trailPen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(trailPen);
        painter.setBrush(Qt::NoBrush);
        
        QPainterPath path;
        path.moveTo(m_trailPoints.first());
        for (int i = 1; i < m_trailPoints.size(); ++i) {
            path.lineTo(m_trailPoints[i]);
        }
        painter.drawPath(path);
        
        painter.restore();
    }
    
    // Draw all points
    for (const PointData &point : m_points) {
        painter.save();
        
        // Set opacity
        painter.setOpacity(point.opacity);
        
        // Create radial gradient for point
        QRadialGradient gradient(point.position, point.size);
        gradient.setColorAt(0, point.color.lighter(150));
        gradient.setColorAt(0.7, point.color);
        gradient.setColorAt(1, point.color.darker(150));
        
        painter.setBrush(gradient);
        painter.setPen(QPen(Qt::black, 1));
        
        // Draw point with shadow
        painter.drawEllipse(point.position, point.size, point.size);
        
        // Draw highlight
        painter.setBrush(Qt::white);
        painter.setOpacity(point.opacity * 0.3);
        painter.drawEllipse(point.position, point.size * 0.3, point.size * 0.3);
        
        painter.restore();
    }
    
    // Draw connecting lines between nearby points
    if (m_points.size() > 1) {
        painter.save();
        painter.setPen(QPen(QColor(100, 100, 100, 50), 1));
        
        for (int i = 0; i < m_points.size(); ++i) {
            for (int j = i + 1; j < m_points.size(); ++j) {
                qreal distance = QLineF(m_points[i].position, m_points[j].position).length();
                if (distance < 100) {
                    qreal alpha = 1.0 - (distance / 100.0);
                    painter.setPen(QPen(QColor(100, 100, 100, alpha * 50), 1));
                    painter.drawLine(m_points[i].position, m_points[j].position);
                }
            }
        }
        
        painter.restore();
    }
    
    // Draw info text (without transformations)
    painter.resetTransform();
    drawInfoText(painter);
    
    // Draw frame
    painter.setPen(QPen(Qt::gray, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
}

void PlatformAgnosticWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_isDrawing = true;
        m_lastMousePos = event->pos();
        
        // Add point at click location
        addPoint(event->pos());
        
        // Start trail
        m_trailPoints.clear();
        m_trailPoints.append(event->pos());
    } else if (event->button() == Qt::RightButton) {
        // Right click for panning
        m_lastMousePos = event->pos();
    }
}

void PlatformAgnosticWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_isDrawing && (event->buttons() & Qt::LeftButton)) {
        // Add point during drag
        addPoint(event->pos(), 0.5);
        
        // Add to trail
        m_trailPoints.append(event->pos());
        if (m_trailPoints.size() > 100) {
            m_trailPoints.removeFirst();
        }
    } else if (event->buttons() & Qt::RightButton) {
        // Pan with right button drag
        QPoint delta = event->pos() - m_lastMousePos;
        m_panOffset += delta;
        m_lastMousePos = event->pos();
        update();
    }
}

void PlatformAgnosticWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_isDrawing = false;
    }
}

void PlatformAgnosticWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    
    // Keep points within bounds
    for (PointData &point : m_points) {
        point.position.setX(qBound(0.0, point.position.x(), (double)width()));
        point.position.setY(qBound(0.0, point.position.y(), (double)height()));
    }
}

void PlatformAgnosticWidget::wheelEvent(QWheelEvent *event)
{
    // Zoom with mouse wheel
    qreal zoomFactor = 1.0;
    if (event->angleDelta().y() > 0) {
        zoomFactor = 1.1;
    } else {
        zoomFactor = 1.0 / 1.1;
    }
    
    m_zoom *= zoomFactor;
    m_zoom = qBound(0.1, m_zoom, 10.0);
    
    update();
    event->accept();
}

void PlatformAgnosticWidget::tabletEvent(QTabletEvent *event)
{
    // Handle tablet pressure for more natural drawing
    switch (event->type()) {
    case QEvent::TabletPress:
        m_isDrawing = true;
        addPoint(event->pos(), event->pressure());
        break;
        
    case QEvent::TabletMove:
        if (m_isDrawing) {
            addPoint(event->pos(), event->pressure());
        }
        break;
        
    case QEvent::TabletRelease:
        m_isDrawing = false;
        break;
        
    default:
        break;
    }
    
    event->accept();
}

// void PlatformAgnosticWidget::pinchTriggered(QPinchGesture *gesture)
// {
//     QPinchGesture::ChangeFlags changeFlags = gesture->changeFlags();
    
//     if (changeFlags & QPinchGesture::ScaleFactorChanged) {
//         m_zoom *= gesture->scaleFactor();
//         m_zoom = qBound(0.1, m_zoom, 10.0);
//     }
    
//     if (gesture->state() == Qt::GestureFinished) {
//         // Gesture completed
//     }
    
//     update();
// }

void PlatformAgnosticWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    
    // Start animation when shown
    if (m_animationEnabled && !m_animationTimer->isActive()) {
        m_animationTimer->start();
    }
}
void PlatformAgnosticWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    
    // Stop animation when hidden
    if (m_animationTimer->isActive()) {
        m_animationTimer->stop();
    }
}