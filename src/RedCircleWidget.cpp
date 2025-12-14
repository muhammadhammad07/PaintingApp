#include "RedCircleWidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QDebug>
#include <QRandomGenerator>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QConicalGradient>
#include <QEasingCurve>
#include <QtMath>

RedCircleWidget::RedCircleWidget(QWidget *parent)
    : QWidget(parent)
    , m_circleColor(Qt::red)
    , m_colorMode(Fixed)
    , m_currentColorIndex(0)
    , m_circleSize(80.0)
    , m_targetSize(80.0)
    , m_rotationAngle(0.0)
    , m_pulsePhase(0.0)
    , m_isHovered(false)
    , m_isPressed(false)
    , m_pulseEnabled(true)
    , m_rotationEnabled(false)
    , m_interactive(true)
{
    setMinimumSize(100, 100);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    
    // Initialize colors
    initializeColors();
    
    // Initialize animations
    initializeAnimations();
    
    // Set initial state
    updateVisualState();
}

RedCircleWidget::~RedCircleWidget()
{
    if (m_colorTimer) m_colorTimer->stop();
    if (m_pulseTimer) m_pulseTimer->stop();
    if (m_rotationTimer) m_rotationTimer->stop();
}

void RedCircleWidget::initializeColors()
{
    // Predefined random colors
    m_randomColors = {
        Qt::red, Qt::green, Qt::blue, Qt::yellow,
        Qt::cyan, Qt::magenta, QColor(255, 165, 0), // Orange
        QColor(128, 0, 128), // Purple
        Qt::darkRed, Qt::darkGreen, Qt::darkBlue,
        Qt::darkYellow, Qt::darkCyan, Qt::darkMagenta
    };
    
    // Gradient colors
    m_gradientStart = Qt::red;
    m_gradientEnd = Qt::blue;
}

void RedCircleWidget::initializeAnimations()
{
    // Color animation
    m_colorAnimation = new QPropertyAnimation(this, "circleColor");
    m_colorAnimation->setDuration(500);
    m_colorAnimation->setEasingCurve(QEasingCurve::InOutQuad);
    
    // Size animation
    m_sizeAnimation = new QPropertyAnimation(this, "circleSize");
    m_sizeAnimation->setDuration(200);
    m_sizeAnimation->setEasingCurve(QEasingCurve::OutBack);
    
    // Rotation animation
    m_rotationAnimation = new QPropertyAnimation(this, "rotationAngle");
    m_rotationAnimation->setDuration(2000);
    m_rotationAnimation->setStartValue(0);
    m_rotationAnimation->setEndValue(360);
    m_rotationAnimation->setLoopCount(-1); // Infinite loop
    
    // Click animation sequence
    m_clickAnimation = new QSequentialAnimationGroup(this);
    
    QPropertyAnimation *pressAnim = new QPropertyAnimation(this, "circleSize");
    pressAnim->setDuration(100);
    pressAnim->setEasingCurve(QEasingCurve::OutQuad);
    
    QPropertyAnimation *releaseAnim = new QPropertyAnimation(this, "circleSize");
    releaseAnim->setDuration(200);
    releaseAnim->setEasingCurve(QEasingCurve::OutBack);
    
    m_clickAnimation->addAnimation(pressAnim);
    m_clickAnimation->addAnimation(releaseAnim);
    
    // Color timer for random/animated modes
    m_colorTimer = new QTimer(this);
    m_colorTimer->setInterval(2000); // Change color every 2 seconds
    connect(m_colorTimer, &QTimer::timeout, this, &RedCircleWidget::animateColor);
    
    // Pulse timer
    m_pulseTimer = new QTimer(this);
    m_pulseTimer->setInterval(16); // ~60 FPS
    connect(m_pulseTimer, &QTimer::timeout, this, &RedCircleWidget::animatePulse);
    
    // Rotation timer
    m_rotationTimer = new QTimer(this);
    m_rotationTimer->setInterval(16);
    connect(m_rotationTimer, &QTimer::timeout, this, &RedCircleWidget::animateRotation);
}

QColor RedCircleWidget::getNextColor() const
{
    switch (m_colorMode) {
    case Fixed:
        return m_circleColor;
        
    case Random:
        if (m_randomColors.isEmpty()) return Qt::red;
        return m_randomColors[QRandomGenerator::global()->bounded(m_randomColors.size())];
        
    case Gradient: {
        // Create interpolated color
        qreal factor = (sin(m_pulsePhase * 2 * M_PI) + 1) / 2;
        return QColor(
            m_gradientStart.red() * (1 - factor) + m_gradientEnd.red() * factor,
            m_gradientStart.green() * (1 - factor) + m_gradientEnd.green() * factor,
            m_gradientStart.blue() * (1 - factor) + m_gradientEnd.blue() * factor
        );
    }
        
    case Animated:
        // Cycle through colors
        if (m_randomColors.isEmpty()) return Qt::red;
        return m_randomColors[m_currentColorIndex];
        
    default:
        return Qt::red;
    }
}

QBrush RedCircleWidget::getCurrentBrush() const
{
    QColor color = getNextColor();
    
    if (m_colorMode == Gradient) {
        // Create radial gradient
        QRadialGradient gradient(rect().center(), m_circleSize);
        gradient.setColorAt(0, color.lighter(150));
        gradient.setColorAt(0.7, color);
        gradient.setColorAt(1, color.darker(150));
        return QBrush(gradient);
    } else {
        // Create simple radial gradient for depth
        QRadialGradient gradient(rect().center(), m_circleSize);
        gradient.setColorAt(0, color.lighter(120));
        gradient.setColorAt(0.8, color);
        gradient.setColorAt(1, color.darker(120));
        return QBrush(gradient);
    }
}

void RedCircleWidget::animateColor()
{
    if (m_colorMode == Animated && !m_randomColors.isEmpty()) {
        m_currentColorIndex = (m_currentColorIndex + 1) % m_randomColors.size();
        setCircleColor(m_randomColors[m_currentColorIndex]);
    } else if (m_colorMode == Random) {
        setCircleColor(getNextColor());
    }
}

void RedCircleWidget::animatePulse()
{
    if (m_pulseEnabled) {
        m_pulsePhase += 0.02; // Adjust speed
        if (m_pulsePhase >= 1.0) {
            m_pulsePhase = 0.0;
        }
        update();
    }
}

void RedCircleWidget::animateRotation()
{
    if (m_rotationEnabled) {
        m_rotationAngle += 1.0; // 1 degree per frame
        if (m_rotationAngle >= 360.0) {
            m_rotationAngle = 0.0;
        }
        update();
    }
}

void RedCircleWidget::startClickAnimation()
{
    if (!m_interactive) return;
    
    // Set up press animation
    QPropertyAnimation *pressAnim = qobject_cast<QPropertyAnimation*>(m_clickAnimation->animationAt(0));
    if (pressAnim) {
        pressAnim->setStartValue(m_circleSize);
        pressAnim->setEndValue(m_circleSize * 0.8);
    }
    
    // Set up release animation
    QPropertyAnimation *releaseAnim = qobject_cast<QPropertyAnimation*>(m_clickAnimation->animationAt(1));
    if (releaseAnim) {
        releaseAnim->setStartValue(m_circleSize * 0.8);
        releaseAnim->setEndValue(m_targetSize);
    }
    
    m_clickAnimation->start();
}

void RedCircleWidget::updateVisualState()
{
    // Update timers based on settings
    if (!isVisible()) {
        // Stop all timers if not visible
        if (m_colorTimer) m_colorTimer->stop();
        if (m_pulseTimer) m_pulseTimer->stop();
        if (m_rotationTimer) m_rotationTimer->stop();
        return;
    }
    
    if (m_colorMode == Animated || m_colorMode == Random) {
        m_colorTimer->start();
    } else {
        m_colorTimer->stop();
    }
    
    if (m_pulseEnabled) {
        m_pulseTimer->start();
    } else {
        m_pulseTimer->stop();
    }
    
    if (m_rotationEnabled) {
        m_rotationTimer->start();
    } else {
        m_rotationTimer->stop();
        m_rotationAngle = 0.0;
    }
    
    update();
}

void RedCircleWidget::setColorMode(ColorMode mode)
{
    if (m_colorMode == mode) return;
    
    m_colorMode = mode;
    updateVisualState();
}

void RedCircleWidget::setFixedColor(const QColor &color)
{
    m_circleColor = color;
    emit colorChanged(color);
    update();
}

void RedCircleWidget::setRandomColors(const QVector<QColor> &colors)
{
    m_randomColors = colors;
    if (m_randomColors.isEmpty()) {
        m_randomColors = {Qt::red};
    }
    update();
}

void RedCircleWidget::setGradientColors(const QColor &start, const QColor &end)
{
    m_gradientStart = start;
    m_gradientEnd = end;
    update();
}

void RedCircleWidget::setAnimationSpeed(int ms)
{
    m_colorTimer->setInterval(ms);
    m_colorAnimation->setDuration(ms);
}

void RedCircleWidget::setPulseEnabled(bool enabled)
{
    m_pulseEnabled = enabled;
    updateVisualState();
}

void RedCircleWidget::setRotationEnabled(bool enabled)
{
    m_rotationEnabled = enabled;
    updateVisualState();
}

void RedCircleWidget::setInteractive(bool enabled)
{
    m_interactive = enabled;
    setMouseTracking(enabled);
}

void RedCircleWidget::setCircleColor(const QColor &color)
{
    if (m_circleColor == color) return;
    
    if (m_colorMode == Fixed || m_colorMode == Animated) {
        // Animate color change
        m_colorAnimation->stop();
        m_colorAnimation->setStartValue(m_circleColor);
        m_colorAnimation->setEndValue(color);
        m_colorAnimation->start();
    }
    
    m_circleColor = color;
    emit colorChanged(color);
    update();
}

void RedCircleWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateVisualState();  // This will start appropriate timers
}

void RedCircleWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    
    // Stop all timers when hidden
    if (m_colorTimer) m_colorTimer->stop();
    if (m_pulseTimer) m_pulseTimer->stop();
    if (m_rotationTimer) m_rotationTimer->stop();
    
    // Stop animations
    if (m_colorAnimation) m_colorAnimation->stop();
    if (m_clickAnimation) m_clickAnimation->stop();
}

void RedCircleWidget::setCircleSize(qreal size)
{
    if (qFuzzyCompare(m_circleSize, size)) return;
    
    m_circleSize = size;
    update();
}

void RedCircleWidget::setRotationAngle(qreal angle)
{
    if (qFuzzyCompare(m_rotationAngle, angle)) return;
    
    m_rotationAngle = angle;
    update();
}

void RedCircleWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | 
                          QPainter::SmoothPixmapTransform);
    
    // Apply rotation
    painter.save();
    painter.translate(rect().center());
    painter.rotate(m_rotationAngle);
    painter.translate(-rect().center());
    
    // Draw background
    drawBackground(painter);
    
    // Draw circle
    drawCircle(painter);
    
    // Draw effects
    drawEffects(painter);
    
    painter.restore();
    
    // Draw text (without rotation)
    drawText(painter);
}

void RedCircleWidget::drawBackground(QPainter &painter)
{
    // Draw rounded rectangle background
    QRect bgRect = rect().adjusted(5, 5, -5, -5);
    
    QLinearGradient gradient(bgRect.topLeft(), bgRect.bottomRight());
    gradient.setColorAt(0, QColor(240, 240, 240));
    gradient.setColorAt(1, QColor(220, 220, 220));
    
    painter.setPen(QPen(Qt::gray, 1));
    painter.setBrush(gradient);
    painter.drawRoundedRect(bgRect, 10, 10);
    
    // Draw subtle shadow
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 30));
    painter.drawRoundedRect(bgRect.translated(1, 1), 10, 10);
}

void RedCircleWidget::drawCircle(QPainter &painter)
{
    QPointF center = rect().center();

    // Apply pulse effect
    qreal pulseSize = m_circleSize;
    if (m_pulseEnabled) {
        pulseSize *= (0.9 + 0.1 * sin(m_pulsePhase * 2 * M_PI));
    }

    // Draw outer glow
    if (m_isHovered || m_isPressed) {
        painter.setPen(Qt::NoPen);

        QRadialGradient glow(center, pulseSize * 1.5);
        glow.setColorAt(0, QColor(255, 255, 200, 100));
        glow.setColorAt(1, QColor(255, 255, 200, 0));

        painter.setBrush(glow);

        QRectF glowRect(center.x() - pulseSize * 1.5, center.y() - pulseSize * 1.5,
                        pulseSize * 3.0, pulseSize * 3.0);
        painter.drawEllipse(glowRect);
    }

    // Draw main circle
    painter.setPen(QPen(Qt::black, 2));
    painter.setBrush(getCurrentBrush());

    QRectF mainRect(center.x() - pulseSize, center.y() - pulseSize,
                    pulseSize * 2, pulseSize * 2);
    painter.drawEllipse(mainRect);

    // Draw inner highlight
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 100));

    qreal innerRadius = pulseSize * 0.7;
    QRectF highlightRect(center.x() - innerRadius, center.y() - innerRadius,
                         innerRadius * 2, innerRadius * 2);
    painter.drawEllipse(highlightRect);
}

void RedCircleWidget::drawText(QPainter &painter)
{
    // Draw color mode label
    QString modeText;
    switch (m_colorMode) {
    case Fixed: modeText = QStringLiteral("Fixed Color"); break;
    case Random: modeText = QStringLiteral("Random Colors"); break;
    case Gradient: modeText = QStringLiteral("Gradient"); break;
    case Animated: modeText = QStringLiteral("Animated"); break;
    }
    
    // Draw current color name
    QString colorText = m_circleColor.name().toUpper();
    
    QFont font = painter.font();
    font.setPointSize(10);
    painter.setFont(font);
    
    painter.setPen(Qt::darkGray);
    
    // Draw labels
    painter.drawText(rect().adjusted(10, 10, -10, -30), 
                    Qt::AlignTop | Qt::AlignLeft, modeText);
    painter.drawText(rect().adjusted(10, 25, -10, -10), 
                    Qt::AlignTop | Qt::AlignLeft, colorText);
    
    // Draw instructions
    if (m_interactive) {
        font.setPointSize(8);
        painter.setFont(font);
        painter.drawText(rect().adjusted(10, 0, -10, -10), 
                        Qt::AlignBottom | Qt::AlignLeft, 
                        QStringLiteral("Click to change color"));
    }
}

void RedCircleWidget::drawEffects(QPainter &painter)
{
    QPointF center = rect().center();

    // Draw hover effect
    if (m_isHovered) {
        QRadialGradient hoverGradient(center, qMin(width(), height()) / 2.0);
        hoverGradient.setColorAt(0, QColor(255, 255, 200, 30));
        hoverGradient.setColorAt(1, QColor(255, 255, 200, 0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(hoverGradient);
        painter.drawRect(rect());
    }

    // Draw press effect
    if (m_isPressed) {
        qreal radius = m_circleSize * 1.2;
        QRadialGradient pressGradient(center, radius);
        pressGradient.setColorAt(0, QColor(200, 200, 255, 80));
        pressGradient.setColorAt(1, QColor(200, 200, 255, 0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(pressGradient);

        QRectF pressRect(center.x() - radius, center.y() - radius,
                         radius * 2, radius * 2);
        painter.drawEllipse(pressRect);
    }
}

void RedCircleWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_interactive) {
        m_isPressed = true;
        
        // Start click animation
        startClickAnimation();
        
        update();
        event->accept();
    }
}

void RedCircleWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_isPressed && m_interactive) {
        m_isPressed = false;
        
        // Change color based on mode
        if (m_colorMode == Fixed) {
            // Cycle through fixed colors
            static int fixedColorIndex = 0;
            QVector<QColor> fixedColors = {Qt::red, Qt::blue, Qt::green, Qt::yellow};
            setFixedColor(fixedColors[fixedColorIndex]);
            fixedColorIndex = (fixedColorIndex + 1) % fixedColors.size();
        } else if (m_colorMode == Random) {
            setCircleColor(getNextColor());
        } else if (m_colorMode == Animated) {
            // Toggle animation
            m_colorTimer->setSingleShot(false);
            m_colorTimer->start();
        }
        
        emit clicked();
        update();
        event->accept();
    }
}

void RedCircleWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_interactive) {
        // Cycle through color modes on double click
        int nextMode = (static_cast<int>(m_colorMode) + 1) % 4;
        setColorMode(static_cast<ColorMode>(nextMode));
        
        emit doubleClicked();
        event->accept();
    }
}

void RedCircleWidget::enterEvent(QEnterEvent *event)
{
    Q_UNUSED(event);
    m_isHovered = true;
    emit hoverStateChanged(true);
    update();
}

void RedCircleWidget::leaveEvent(QEvent *event)
{
    Q_UNUSED(event);
    m_isHovered = false;
    m_isPressed = false;
    emit hoverStateChanged(false);
    update();
}

void RedCircleWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    
    // Adjust circle size based on new widget size
    int minDim = qMin(width(), height());
    m_targetSize = minDim / 3;
    m_circleSize = m_targetSize;
    
    update();
}