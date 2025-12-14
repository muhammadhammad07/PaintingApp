#include "CounterWidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QEnterEvent>
#include <QEasingCurve>
#include <QTimer>
#include <QDebug>
#include <QtMath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QConicalGradient>

CounterWidget::CounterWidget(QWidget *parent)
    : QWidget(parent)
    , m_value(0)
    , m_targetValue(0)
    , m_isHovered(false)
    , m_isPressed(false)
    , m_animationEnabled(true)
    , m_animationProgress(0.0)
    , m_visualEffectsEnabled(true)
    , m_scaleFactor(1.0)
    , m_rotationAngle(0.0)
    , m_glowIntensity(0.0)
    , m_valueAnimation(nullptr)
    , m_pulseAnimation(nullptr)
    , m_animationGroup(nullptr)
{
    setMinimumSize(150, 150);
    setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    
    // Initialize colors
    m_backgroundColor = QColor(240, 240, 240);
    m_textColor = QColor(50, 50, 50);
    m_circleColorPositive = QColor(100, 200, 100); // Green for positive
    m_circleColorNegative = QColor(220, 100, 100); // Red for negative
    m_circleColorZero = QColor(150, 150, 150);     // Gray for zero
    m_highlightColor = QColor(255, 255, 200, 100);
    
    // Initialize animations
    initializeAnimations();
    
    // Set initial visual state
    updateVisualProperties();
}

CounterWidget::~CounterWidget()
{
    if (m_animationGroup) {
        m_animationGroup->stop();
    }
}

void CounterWidget::initializeAnimations()
{
    // Value animation
    m_valueAnimation = new QPropertyAnimation(this, "animationProgress");
    m_valueAnimation->setDuration(300);
    m_valueAnimation->setEasingCurve(QEasingCurve::OutBack);
    
    // Pulse animation
    m_pulseAnimation = new QPropertyAnimation(this, "scaleFactor");
    m_pulseAnimation->setDuration(150);
    m_pulseAnimation->setKeyValueAt(0, 1.0);
    m_pulseAnimation->setKeyValueAt(0.5, 1.1);
    m_pulseAnimation->setKeyValueAt(1, 1.0);
    m_pulseAnimation->setEasingCurve(QEasingCurve::OutQuad);
    
    // Animation group
    m_animationGroup = new QSequentialAnimationGroup(this);
    m_animationGroup->addAnimation(m_pulseAnimation);
    m_animationGroup->addAnimation(m_valueAnimation);
    
    connect(m_animationGroup, &QSequentialAnimationGroup::finished,
            this, &CounterWidget::onAnimationFinished);
}

void CounterWidget::updateVisualProperties()
{
    // Update based on current value
    if (m_value > 0) {
        m_highlightColor = QColor(200, 255, 200, 100);
    } else if (m_value < 0) {
        m_highlightColor = QColor(255, 200, 200, 100);
    } else {
        m_highlightColor = QColor(230, 230, 230, 100);
    }
}

void CounterWidget::animateValueChange(int from, int to)
{
    if (!m_animationEnabled || from == to) {
        m_animationProgress = 1.0;
        update();
        return;
    }
    
    m_valueAnimation->setStartValue(0.0);
    m_valueAnimation->setEndValue(1.0);
    
    m_animationGroup->start();
    emit animationStarted();
}

void CounterWidget::pulseAnimation()
{
    if (m_animationEnabled) {
        m_pulseAnimation->start();
    }
}

void CounterWidget::setAnimationProgress(qreal progress)
{
    if (qFuzzyCompare(m_animationProgress, progress))
        return;
    
    m_animationProgress = progress;
    update();
}

void CounterWidget::onAnimationFinished()
{
    emit animationFinished();
}

void CounterWidget::increment()
{
    int oldValue = m_value;
    m_value++;
    m_targetValue = m_value;
    
    emit valueChanged(m_value);
    updateVisualProperties();
    animateValueChange(oldValue, m_value);
}

void CounterWidget::decrement()
{
    int oldValue = m_value;
    m_value--;
    m_targetValue = m_value;
    
    emit valueChanged(m_value);
    updateVisualProperties();
    animateValueChange(oldValue, m_value);
}

void CounterWidget::reset()
{
    if (m_value == 0) return;
    
    int oldValue = m_value;
    m_value = 0;
    m_targetValue = m_value;
    
    emit valueChanged(m_value);
    updateVisualProperties();
    animateValueChange(oldValue, m_value);
}

void CounterWidget::setValue(int value)
{
    if (m_value == value) return;
    
    int oldValue = m_value;
    m_value = value;
    m_targetValue = m_value;
    
    emit valueChanged(m_value);
    updateVisualProperties();
    animateValueChange(oldValue, m_value);
}

void CounterWidget::setAnimationEnabled(bool enabled)
{
    m_animationEnabled = enabled;
}

void CounterWidget::setAnimationSpeed(int ms)
{
    m_valueAnimation->setDuration(ms);
    m_pulseAnimation->setDuration(ms / 2);
}

void CounterWidget::setVisualEffectsEnabled(bool enabled)
{
    m_visualEffectsEnabled = enabled;
    update();
}

void CounterWidget::setBackgroundColor(const QColor &color)
{
    m_backgroundColor = color;
    update();
}

void CounterWidget::setTextColor(const QColor &color)
{
    m_textColor = color;
    update();
}

void CounterWidget::setCircleColorPositive(const QColor &color)
{
    m_circleColorPositive = color;
    update();
}

void CounterWidget::setCircleColorNegative(const QColor &color)
{
    m_circleColorNegative = color;
    update();
}

void CounterWidget::setCircleColorZero(const QColor &color)
{
    m_circleColorZero = color;
    update();
}

void CounterWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | 
                          QPainter::SmoothPixmapTransform);
    
    // Apply scale transformation for pulse effect
    painter.save();
    QPoint center = rect().center();
    painter.translate(center);
    painter.scale(m_scaleFactor, m_scaleFactor);
    painter.translate(-center);
    
    // Draw background
    drawBackground(painter);
    
    // Draw circle with animation
    drawCircle(painter);
    
    // Draw text
    drawText(painter);
    
    // Draw effects (hover, press, etc.)
    if (m_visualEffectsEnabled) {
        drawEffects(painter);
    }
    
    painter.restore();
}

void CounterWidget::drawBackground(QPainter &painter)
{
    // Draw rounded rectangle background
    QRect bgRect = rect().adjusted(5, 5, -5, -5);
    
    QLinearGradient gradient(bgRect.topLeft(), bgRect.bottomRight());
    gradient.setColorAt(0, m_backgroundColor.lighter(110));
    gradient.setColorAt(1, m_backgroundColor.darker(110));
    
    painter.setPen(QPen(Qt::gray, 1));
    painter.setBrush(gradient);
    painter.drawRoundedRect(bgRect, 15, 15);
    
    // Draw subtle shadow
    if (m_visualEffectsEnabled) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 30));
        painter.drawRoundedRect(bgRect.translated(1, 1), 15, 15);
    }
}

void CounterWidget::drawCircle(QPainter &painter)
{
    // Calculate circle size based on value and animation
    int baseSize = qMin(width(), height()) / 3;
    int valueSize = abs(m_value) * 5;
    qreal animatedSize = baseSize + valueSize * m_animationProgress;
    
    // Choose circle color based on value
    QColor circleColor;
    if (m_value > 0) {
        circleColor = m_circleColorPositive;
    } else if (m_value < 0) {
        circleColor = m_circleColorNegative;
    } else {
        circleColor = m_circleColorZero;
    }
    
    // Apply animation to color intensity
    if (m_animationProgress < 1.0) {
        circleColor.setAlphaF(circleColor.alphaF() * m_animationProgress);
    }
    
    // Create radial gradient for the circle
    QPoint center = rect().center();
    QRadialGradient gradient(center, animatedSize);
    gradient.setColorAt(0, circleColor.lighter(150));
    gradient.setColorAt(0.7, circleColor);
    gradient.setColorAt(1, circleColor.darker(150));
    
    painter.setPen(QPen(Qt::black, 2));
    painter.setBrush(gradient);
    painter.drawEllipse(QPointF(center), animatedSize, animatedSize);
    
    // Draw inner circle for depth
    if (m_visualEffectsEnabled) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 255, 255, 80));
        painter.drawEllipse(QPointF(center), animatedSize * 0.7, animatedSize * 0.7);
    }
}

void CounterWidget::drawText(QPainter &painter)
{
    // Draw the counter value
    QString valueText = QString::number(m_value);
    
    QFont font = painter.font();
    font.setPointSize(24);
    font.setBold(true);
    painter.setFont(font);
    
    painter.setPen(m_textColor);
    
    // Add drop shadow
    if (m_visualEffectsEnabled) {
        painter.setPen(QColor(0, 0, 0, 100));
        painter.drawText(rect().translated(1, 1), Qt::AlignCenter, valueText);
    }
    
    painter.setPen(m_textColor);
    painter.drawText(rect(), Qt::AlignCenter, valueText);
    
    // Draw label
    font.setPointSize(10);
    font.setBold(false);
    painter.setFont(font);
    painter.setPen(Qt::darkGray);
    painter.drawText(rect().adjusted(0, 0, 0, -20), Qt::AlignCenter | Qt::AlignBottom, QStringLiteral("Counter"));
}

void CounterWidget::drawEffects(QPainter &painter)
{
    // Draw hover effect
    if (m_isHovered) {
        QRadialGradient hoverGradient(rect().center(), qMin(width(), height()) / 2);
        hoverGradient.setColorAt(0, QColor(255, 255, 200, 50));
        hoverGradient.setColorAt(1, QColor(255, 255, 200, 0));
        
        painter.setPen(Qt::NoPen);
        painter.setBrush(hoverGradient);
        painter.drawRect(rect());
    }
    
    // Draw press effect
    if (m_isPressed) {
        QRadialGradient pressGradient(m_pressPos, 50);
        pressGradient.setColorAt(0, QColor(200, 200, 255, 100));
        pressGradient.setColorAt(1, QColor(200, 200, 255, 0));
        
        painter.setPen(Qt::NoPen);
        painter.setBrush(pressGradient);
        painter.drawEllipse(m_pressPos, 50, 50);
    }
}

void CounterWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_isPressed = true;
        m_pressPos = event->pos();
        
        // Pulse animation on press
        pulseAnimation();
        
        update();
        event->accept();
    }
}

void CounterWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_isPressed) {
        m_isPressed = false;
        
        // Determine action based on click position
        QPoint pos = event->pos();
        QRect widgetRect = this->rect();
        
        if (pos.x() < widgetRect.width() / 2) {
            decrement();
        } else {
            increment();
        }
        
        update();
        event->accept();
    }
}

void CounterWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_isPressed) {
        m_pressPos = event->pos();
        update();
    }
}

void CounterWidget::enterEvent(QEnterEvent *event)
{
    Q_UNUSED(event);
    m_isHovered = true;
    update();
}

void CounterWidget::leaveEvent(QEvent *event)
{
    Q_UNUSED(event);
    m_isHovered = false;
    m_isPressed = false;
    update();
}

void CounterWidget::wheelEvent(QWheelEvent *event)
{
    // Use mouse wheel to increment/decrement
    if (event->angleDelta().y() > 0) {
        increment();
    } else {
        decrement();
    }
    
    event->accept();
}