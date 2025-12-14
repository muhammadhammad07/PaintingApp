#include "EfficientWidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QWheelEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <QDebug>
#include <QRandomGenerator>
#include <QtMath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QConicalGradient>
#include <QThread>
#include <QMutexLocker>
#include <QTime>


#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>


EfficientWidget::EfficientWidget(QWidget *parent)
    : QWidget(parent)
    , m_optimizationsEnabled(true)
    , m_targetFPS(60)
    , m_currentFPS(0)
    , m_averageFrameTime(0)
    , m_particleCount(100)
    , m_threadRunning(false)
    , m_updateThread(nullptr)
{
    setMinimumSize(400, 300);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent); // Better performance
    
    // Initialize optimization state
    m_optimization.dirtyRegionsEnabled = true;
    m_optimization.doubleBufferingEnabled = true;
    m_optimization.threadedUpdates = false;
    m_optimization.renderMode = 0; // Immediate
    m_optimization.frameCount = 0;
    m_optimization.totalFrameTime = 0;
    m_optimization.lastFrameTime = 0;
    
    // Initialize timers
    m_animationTimer = new QTimer(this);
    m_statsTimer = new QTimer(this);
    m_frameTimer.start();
    
    // Set up timers
    connect(m_animationTimer, &QTimer::timeout, this, &EfficientWidget::updateParticles);
    connect(m_statsTimer, &QTimer::timeout, this, &EfficientWidget::updateStatistics);
    
    // Initialize particles
    initializeParticles();
    
    // Set up optimization
    initializeOptimizations();
    
    // Start with animation stopped
    m_animationTimer->stop();
    m_statsTimer->start(1000); // Update stats every second
    
    // Set background
    setAutoFillBackground(false); // Manual background painting for performance
}

EfficientWidget::~EfficientWidget()
{
    stopAnimation();
    
    if (m_updateThread) {
        m_threadRunning = false;
        m_updateThread->quit();
        m_updateThread->wait();
        delete m_updateThread;
    }
}

void EfficientWidget::initializeParticles()
{
    m_particles.clear();
    m_attractors.clear();
    m_repellers.clear();
    
    // Create attractors
    int attractorCount = 3;
    for (int i = 0; i < attractorCount; ++i) {
        m_attractors.append(QPointF(
            QRandomGenerator::global()->bounded(width()),
            QRandomGenerator::global()->bounded(height())
        ));
    }
    
    // Create repellers
    int repellerCount = 2;
    for (int i = 0; i < repellerCount; ++i) {
        m_repellers.append(QPointF(
            QRandomGenerator::global()->bounded(width()),
            QRandomGenerator::global()->bounded(height())
        ));
    }
    
    // Create particles
    m_particles.resize(m_particleCount);
    for (int i = 0; i < m_particleCount; ++i) {
        Particle &p = m_particles[i];
        
        p.position = QPointF(
            QRandomGenerator::global()->bounded(width()),
            QRandomGenerator::global()->bounded(height())
        );
        
        p.velocity = QPointF(
            QRandomGenerator::global()->bounded(-2, 2),
            QRandomGenerator::global()->bounded(-2, 2)
        );
        
        // Random color
        p.color = QColor::fromHsv(
            QRandomGenerator::global()->bounded(360),
            150 + QRandomGenerator::global()->bounded(100),
            150 + QRandomGenerator::global()->bounded(100)
        );
        
        p.size = 2.0 + QRandomGenerator::global()->bounded(8.0);
        p.life = 1.0;
        p.age = QRandomGenerator::global()->bounded(1.0);
        p.type = QRandomGenerator::global()->bounded(3); // 0=normal, 1=attractor, 2=repeller
    }
}

void EfficientWidget::initializeOptimizations()
{
    // Create cache buffer if double buffering is enabled
    if (m_optimization.doubleBufferingEnabled) {
        m_optimization.cacheBuffer = QPixmap(size());
        m_optimization.cacheBuffer.fill(Qt::transparent);
    }
    
    // Create update thread if threaded updates are enabled
    if (m_optimization.threadedUpdates) {
        m_updateThread = new QThread(this);
        m_threadRunning = true;
        
        // Move particle updates to separate thread
        connect(this, &EfficientWidget::startThreadedUpdate,
                this, &EfficientWidget::threadedUpdate,
                Qt::QueuedConnection);
    }
}

void EfficientWidget::updateParticle(Particle &particle, qreal deltaTime)
{
    // Apply physics
    applyForces(particle);
    handleCollisions(particle);
    
    // Update position
    particle.position += particle.velocity * deltaTime * 60.0; // Normalize to 60 FPS
    
    // Update age and life
    particle.age += deltaTime;
    particle.life = qMax(0.0, 1.0 - particle.age / 10.0); // 10 second lifespan
    
    // Recycle dead particles
    if (particle.life <= 0.0) {
        recycleParticle(particle);
    }
}

void EfficientWidget::applyForces(Particle &particle)
{
    // Apply attractor forces
    for (const QPointF &attractor : m_attractors) {
        QPointF dir = attractor - particle.position;
        qreal distance = qMax(1.0, QLineF(particle.position, attractor).length());
        qreal force = 100.0 / (distance * distance);
        
        particle.velocity += (dir / distance) * force * 0.1;
    }
    
    // Apply repeller forces
    for (const QPointF &repeller : m_repellers) {
        QPointF dir = particle.position - repeller;
        qreal distance = qMax(1.0, QLineF(particle.position, repeller).length());
        qreal force = 50.0 / (distance * distance);
        
        particle.velocity += (dir / distance) * force * 0.1;
    }
    
    // Apply damping
    particle.velocity *= 0.99;
    
    // Limit velocity
    qreal speed = QLineF(QPointF(0, 0), particle.velocity).length();
    if (speed > 5.0) {
        particle.velocity = (particle.velocity / speed) * 5.0;
    }
}

void EfficientWidget::handleCollisions(Particle &particle)
{
    // Boundary collisions
    if (particle.position.x() < 0) {
        particle.position.setX(0);
        particle.velocity.setX(-particle.velocity.x() * 0.8);
    } else if (particle.position.x() > width()) {
        particle.position.setX(width());
        particle.velocity.setX(-particle.velocity.x() * 0.8);
    }
    
    if (particle.position.y() < 0) {
        particle.position.setY(0);
        particle.velocity.setY(-particle.velocity.y() * 0.8);
    } else if (particle.position.y() > height()) {
        particle.position.setY(height());
        particle.velocity.setY(-particle.velocity.y() * 0.8);
    }
}

void EfficientWidget::recycleParticle(Particle &particle)
{
    particle.position = QPointF(
        QRandomGenerator::global()->bounded(width()),
        QRandomGenerator::global()->bounded(height())
    );
    
    particle.velocity = QPointF(
        QRandomGenerator::global()->bounded(-2, 2),
        QRandomGenerator::global()->bounded(-2, 2)
    );
    
    particle.color = QColor::fromHsv(
        QRandomGenerator::global()->bounded(360),
        150 + QRandomGenerator::global()->bounded(100),
        150 + QRandomGenerator::global()->bounded(100)
    );
    
    particle.size = 2.0 + QRandomGenerator::global()->bounded(8.0);
    particle.life = 1.0;
    particle.age = 0.0;
    particle.type = QRandomGenerator::global()->bounded(3);
}

void EfficientWidget::threadedUpdate()
{
    if (!m_threadRunning) return;
    
    QMutexLocker locker(&m_particleMutex);
    
    // Calculate delta time (aim for target FPS)
    static QElapsedTimer timer;
    qreal deltaTime = timer.isValid() ? timer.restart() / 1000.0 : 0.016; // Default 60 FPS
    
    // Update particles in thread
    for (Particle &particle : m_particles) {
        updateParticle(particle, deltaTime);
    }
    
    // Calculate dirty region for optimization
    calculateDirtyRegion();
    
    // Request update in main thread
    QMetaObject::invokeMethod(this, [this]() {
        if (m_optimization.dirtyRegionsEnabled && m_optimization.dirtyRect.isValid()) {
            update(m_optimization.dirtyRect);
        } else {
            update();
        }
    });
    
    // Schedule next update
    if (m_threadRunning) {
        QMetaObject::invokeMethod(this, "startThreadedUpdate",
                                 Qt::QueuedConnection);
    }
}

void EfficientWidget::calculateDirtyRegion()
{
    if (!m_optimization.dirtyRegionsEnabled) return;
    
    // Calculate bounding rectangle of all moving particles
    QRectF dirtyRect;
    for (const Particle &particle : m_particles) {
        QRectF particleRect = particle.boundingRect();
        if (dirtyRect.isNull()) {
            dirtyRect = particleRect;
        } else {
            dirtyRect = dirtyRect.united(particleRect);
        }
    }
    
    // Add some margin for safety
    m_optimization.dirtyRect = dirtyRect.adjusted(-10, -10, 10, 10).toRect();
}

void EfficientWidget::startAnimation()
{
    if (m_animationTimer->isActive()) return;
    
    // Set timer interval based on target FPS
    int interval = 1000 / m_targetFPS;
    m_animationTimer->setInterval(interval);
    m_animationTimer->start();
    
    // Start threaded updates if enabled
    if (m_optimization.threadedUpdates && m_updateThread && !m_updateThread->isRunning()) {
        m_updateThread->start();
        emit startThreadedUpdate();
    }
}

void EfficientWidget::stopAnimation()
{
    m_animationTimer->stop();
    
    // SIMPLIFIED: Just stop the thread, don't delete it
    if (m_updateThread && m_updateThread->isRunning()) {
        m_threadRunning = false;
        m_updateThread->quit();
        m_updateThread->wait(100); // Wait 100ms max
    }
}

void EfficientWidget::setTargetFPS(int fps)
{
    m_targetFPS = qBound(1, fps, 120);
    
    if (m_animationTimer->isActive()) {
        int interval = 1000 / m_targetFPS;
        m_animationTimer->setInterval(interval);
    }
}

void EfficientWidget::setParticleCount(int count)
{
    m_particleCount = qBound(1, count, 10000);
    
    // Resize particles vector
    int oldSize = m_particles.size();
    m_particles.resize(m_particleCount);
    
    // Initialize new particles
    for (int i = oldSize; i < m_particleCount; ++i) {
        Particle &p = m_particles[i];
        
        p.position = QPointF(
            QRandomGenerator::global()->bounded(width()),
            QRandomGenerator::global()->bounded(height())
        );
        
        p.velocity = QPointF(
            QRandomGenerator::global()->bounded(-2, 2),
            QRandomGenerator::global()->bounded(-2, 2)
        );
        
        p.color = QColor::fromHsv(
            QRandomGenerator::global()->bounded(360),
            150 + QRandomGenerator::global()->bounded(100),
            150 + QRandomGenerator::global()->bounded(100)
        );
        
        p.size = 2.0 + QRandomGenerator::global()->bounded(8.0);
        p.life = 1.0;
        p.age = QRandomGenerator::global()->bounded(1.0);
        p.type = QRandomGenerator::global()->bounded(3);
    }
    
    update();
}

void EfficientWidget::setOptimizationsEnabled(bool enabled)
{
    m_optimizationsEnabled = enabled;
    
    if (enabled) {
        m_optimization.dirtyRegionsEnabled = true;
        m_optimization.doubleBufferingEnabled = true;
    } else {
        m_optimization.dirtyRegionsEnabled = false;
        m_optimization.doubleBufferingEnabled = false;
    }
    
    update();
}

void EfficientWidget::setRenderMode(int mode)
{
    // Only allow modes 0 and 1 (disable threaded mode 2)
    m_optimization.renderMode = qBound(0, mode, 1);
    
    // Ensure threaded updates are off
    m_optimization.threadedUpdates = false;
    
    update();
}

void EfficientWidget::resetStatistics()
{
    m_optimization.frameCount = 0;
    m_optimization.totalFrameTime = 0;
    m_optimization.lastFrameTime = 0;
    m_currentFPS = 0;
    m_averageFrameTime = 0;
    
    emit statsUpdated(QStringLiteral("Statistics reset"));
}

void EfficientWidget::updateParticles()
{
    if (m_optimization.threadedUpdates) {
        // Updates are handled in thread
        return;
    }
    
    // Calculate delta time
    static QElapsedTimer timer;
    qreal deltaTime = timer.isValid() ? timer.restart() / 1000.0 : 0.016;
    
    // Update particles
    for (Particle &particle : m_particles) {
        updateParticle(particle, deltaTime);
    }
    
    // Calculate dirty region for optimization
    calculateDirtyRegion();
    
    // Request update
    if (m_optimization.dirtyRegionsEnabled && m_optimization.dirtyRect.isValid()) {
        update(m_optimization.dirtyRect);
    } else {
        update();
    }
}

void EfficientWidget::updateStatistics()
{
    // Calculate average frame time
    if (m_optimization.frameCount > 0) {
        m_averageFrameTime = m_optimization.totalFrameTime / m_optimization.frameCount;
    }
    
QString stats = QStringLiteral(
    "FPS: %1 | Particles: %2 | Frame Time: %3µs\n"
    "Optimizations: DR-%4 DB-%5 Thread-%6 Mode-%7")
    .arg(m_currentFPS)
    .arg(m_particleCount)
    .arg(m_averageFrameTime)
    .arg(m_optimization.dirtyRegionsEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
    .arg(m_optimization.doubleBufferingEnabled ? QStringLiteral("ON") : QStringLiteral("OFF"))
    .arg(m_optimization.threadedUpdates ? QStringLiteral("ON") : QStringLiteral("OFF"))
    .arg(m_optimization.renderMode == 0 ? QStringLiteral("Immediate") :
         m_optimization.renderMode == 1 ? QStringLiteral("Cached") : QStringLiteral("Threaded"));

    
    emit statsUpdated(stats);
    
    // Reset frame count for next second
    m_optimization.frameCount = 0;
    m_optimization.totalFrameTime = 0;
}

void EfficientWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    
    // Start animation when shown
    if (!m_animationTimer->isActive()) {
        startAnimation();
    }
}

void EfficientWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    
    // Stop animation when hidden
    if (m_animationTimer->isActive()) {
        stopAnimation();
    }
}

void EfficientWidget::paintEvent(QPaintEvent *event)
{
    m_frameTimer.restart();
    m_optimization.frameCount++;
    
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | 
                          QPainter::SmoothPixmapTransform);
    
    if (m_optimization.renderMode == 1 && m_optimization.doubleBufferingEnabled) {
        // Cached mode
        if (m_optimization.cacheBuffer.isNull() || 
            m_optimization.cacheBuffer.size() != size()) {
            m_optimization.cacheBuffer = QPixmap(size());
        }
        
        // Draw to cache buffer if needed
        if (m_optimization.dirtyRect.isValid()) {
            QPainter cachePainter(&m_optimization.cacheBuffer);
            cachePainter.setRenderHints(QPainter::Antialiasing);
            
            // Only update dirty region
            if (m_optimization.dirtyRegionsEnabled) {
                cachePainter.setClipRect(m_optimization.dirtyRect);
            }
            
            drawBackground(cachePainter);
            drawParticles(cachePainter);
            drawForceFields(cachePainter);
        }
        
        // Draw cache buffer to screen
        painter.drawPixmap(0, 0, m_optimization.cacheBuffer);
    } else {
        // Immediate mode
        drawBackground(painter);
        drawParticles(painter);
        drawForceFields(painter);
    }
    
    // Draw statistics and grid (always on top)
    drawGrid(painter);
    drawStatistics(painter);
    
    // Calculate frame time
    m_optimization.lastFrameTime = m_frameTimer.nsecsElapsed() / 1000; // microseconds
    m_optimization.totalFrameTime += m_optimization.lastFrameTime;
    
    // Calculate current FPS
    if (m_optimization.lastFrameTime > 0) {
        m_currentFPS = 1000000 / m_optimization.lastFrameTime;
    }
    
    // Emit performance alert if frame time is too high
    if (m_optimization.lastFrameTime > 16667) { // More than 16.667ms (60 FPS)
        emit performanceAlert(m_optimization.lastFrameTime);
    }
}

void EfficientWidget::drawBackground(QPainter &painter)
{
    // Fill with gradient background
    QLinearGradient gradient(0, 0, 0, height());
    gradient.setColorAt(0, QColor(30, 30, 40));
    gradient.setColorAt(1, QColor(10, 10, 20));
    
    painter.fillRect(rect(), gradient);
    
    // Draw subtle noise pattern
    if (m_optimizationsEnabled) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 5));
        
        for (int i = 0; i < 100; ++i) {
            int x = QRandomGenerator::global()->bounded(width());
            int y = QRandomGenerator::global()->bounded(height());
            int size = QRandomGenerator::global()->bounded(1, 3);
            painter.drawEllipse(x, y, size, size);
        }
    }
}

void EfficientWidget::drawParticles(QPainter &painter)
{
    if (m_particles.isEmpty()) return;
    
    QMutexLocker locker(&m_particleMutex);
    
    // Draw particle trails if optimization allows
    if (m_optimizationsEnabled && m_particleCount < 1000) {
        // Draw connections between nearby particles
        painter.setPen(QPen(QColor(100, 100, 255, 30), 1));
        
        for (int i = 0; i < m_particles.size(); ++i) {
            for (int j = i + 1; j < m_particles.size(); ++j) {
                const Particle &p1 = m_particles[i];
                const Particle &p2 = m_particles[j];
                
                qreal distance = QLineF(p1.position, p2.position).length();
                if (distance < 50) {
                    qreal alpha = 1.0 - (distance / 50.0);
                    painter.setPen(QPen(QColor(100, 100, 255, alpha * 30), 1));
                    painter.drawLine(p1.position, p2.position);
                }
            }
        }
    }
    
    // Draw particles
    for (const Particle &particle : m_particles) {
        painter.save();
        
        // Set opacity based on particle life
        painter.setOpacity(particle.life);
        
        // Create radial gradient for particle
        QRadialGradient gradient(particle.position, particle.size);
        
        // Color based on particle type
        QColor centerColor, edgeColor;
        switch (particle.type) {
        case 1: // Attractor type
            centerColor = QColor(255, 100, 100, 200);
            edgeColor = QColor(255, 50, 50, 50);
            break;
        case 2: // Repeller type
            centerColor = QColor(100, 255, 100, 200);
            edgeColor = QColor(50, 255, 50, 50);
            break;
        default: // Normal type
            centerColor = particle.color.lighter(150);
            edgeColor = particle.color.darker(150);
            break;
        }
        
        gradient.setColorAt(0, centerColor);
        gradient.setColorAt(0.7, particle.color);
        gradient.setColorAt(1, edgeColor);
        
        painter.setBrush(gradient);
        painter.setPen(Qt::NoPen);
        
        // Draw particle with glow effect
        if (m_optimizationsEnabled) {
            // Outer glow
            painter.setBrush(QColor(centerColor.red(), centerColor.green(), 
                                   centerColor.blue(), 50));
            painter.drawEllipse(particle.position, particle.size * 1.5, 
                               particle.size * 1.5);
            
            // Main particle
            painter.setBrush(gradient);
        }
        
        painter.drawEllipse(particle.position, particle.size, particle.size);
        
        // Draw highlight
        painter.setBrush(QColor(255, 255, 255, 100));
        painter.drawEllipse(particle.position, particle.size * 0.3, 
                           particle.size * 0.3);
        
        painter.restore();
    }
}

void EfficientWidget::drawForceFields(QPainter &painter)
{
    if (!m_optimizationsEnabled || (m_attractors.isEmpty() && m_repellers.isEmpty())) {
        return;
    }
    
    // Draw attractors
    painter.setPen(QPen(QColor(255, 100, 100, 100), 2));
    painter.setBrush(QColor(255, 100, 100, 30));
    
    for (const QPointF &attractor : m_attractors) {
        painter.drawEllipse(attractor, 10, 10);
        
        // Draw force field rings
        for (int i = 1; i <= 3; ++i) {
            int radius = 30 * i;
            painter.setPen(QPen(QColor(255, 100, 100, 50 / i), 1, Qt::DashLine));
            painter.drawEllipse(attractor, radius, radius);
        }
    }
    
    // Draw repellers
    painter.setPen(QPen(QColor(100, 255, 100, 100), 2));
    painter.setBrush(QColor(100, 255, 100, 30));
    
    for (const QPointF &repeller : m_repellers) {
        painter.drawEllipse(repeller, 10, 10);
        
        // Draw force field rings
        for (int i = 1; i <= 3; ++i) {
            int radius = 30 * i;
            painter.setPen(QPen(QColor(100, 255, 100, 50 / i), 1, Qt::DashLine));
            painter.drawEllipse(repeller, radius, radius);
        }
    }
}

void EfficientWidget::drawGrid(QPainter &painter)
{
    if (!m_optimizationsEnabled) return;
    
    painter.save();
    painter.setPen(QPen(QColor(255, 255, 255, 20), 1));
    
    // Draw grid lines
    int gridSize = 50;
    
    // Vertical lines
    for (int x = 0; x < width(); x += gridSize) {
        painter.drawLine(x, 0, x, height());
    }
    
    // Horizontal lines
    for (int y = 0; y < height(); y += gridSize) {
        painter.drawLine(0, y, width(), y);
    }
    
    // Draw center lines
    painter.setPen(QPen(QColor(255, 255, 255, 50), 2));
    painter.drawLine(width() / 2, 0, width() / 2, height());
    painter.drawLine(0, height() / 2, width(), height() / 2);
    
    painter.restore();
}

void EfficientWidget::drawStatistics(QPainter &painter)
{
    painter.save();
    
    // Draw semi-transparent background for stats
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 150));
    painter.drawRect(10, 10, 300, 100);
    
    // Draw stats text
    painter.setPen(Qt::white);
    QFont font = painter.font();
    font.setPointSize(9);
    painter.setFont(font);
    
    QStringList stats;
    stats << QStringLiteral("Performance Demo - Efficient Widget");
    stats << QStringLiteral("FPS: %1 (Target: %2)").arg(m_currentFPS).arg(m_targetFPS);
    stats << QStringLiteral("Particles: %1").arg(m_particleCount);
    stats << QStringLiteral("Frame Time: %1µs").arg(m_optimization.lastFrameTime);
    stats << QStringLiteral("Avg Frame Time: %1µs").arg(m_averageFrameTime);
    stats << QStringLiteral("Optimizations: %1")
             .arg(m_optimizationsEnabled ? "Enabled" : "Disabled");
    
    int y = 30;
    for (const QString &stat : stats) {
        painter.drawText(20, y, stat);
        y += 16;
    }
    
    // Draw mode indicator
    QString modeText;
    switch (m_optimization.renderMode) {
    case 0: modeText = QStringLiteral("Immediate Mode"); break;
    case 1: modeText = QStringLiteral("Cached Mode"); break;
    case 2: modeText = QStringLiteral("Threaded Mode"); break;
    }
    
    painter.setPen(QColor(255, 255, 100));
    painter.drawText(20, y + 10, modeText);
    
    // Draw instructions
    painter.setPen(QColor(200, 200, 200));
    painter.drawText(10, height() - 20, 
        QStringLiteral("Mouse wheel: Adjust particle count | Right-click: Toggle optimization"));
    
    painter.restore();
}

void EfficientWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    
    // Update cache buffer size
    if (m_optimization.doubleBufferingEnabled) {
        m_optimization.cacheBuffer = QPixmap(size());
        m_optimization.cacheBuffer.fill(Qt::transparent);
    }
    
    // Keep particles within bounds
    QMutexLocker locker(&m_particleMutex);
    for (Particle &particle : m_particles) {
        particle.position.setX(qBound(0.0, particle.position.x(), (double)width()));
        particle.position.setY(qBound(0.0, particle.position.y(), (double)height()));
    }
    
    // Reposition attractors and repellers
    for (int i = 0; i < m_attractors.size(); ++i) {
        m_attractors[i] = QPointF(
            qBound(0.0, m_attractors[i].x(), (double)width()),
            qBound(0.0, m_attractors[i].y(), (double)height())
        );
    }
    
    for (int i = 0; i < m_repellers.size(); ++i) {
        m_repellers[i] = QPointF(
            qBound(0.0, m_repellers[i].x(), (double)width()),
            qBound(0.0, m_repellers[i].y(), (double)height())
        );
    }
    
    update();
}


void EfficientWidget::wheelEvent(QWheelEvent *event)
{
    // Adjust particle count with mouse wheel
    int delta = event->angleDelta().y() / 120; // Standard wheel step
    
    if (event->modifiers() & Qt::ControlModifier) {
        // Adjust FPS with Ctrl+wheel
        setTargetFPS(m_targetFPS + delta * 5);
    } else {
        // Adjust particle count with wheel
        setParticleCount(m_particleCount + delta * 10);
    }
    
    event->accept();
}