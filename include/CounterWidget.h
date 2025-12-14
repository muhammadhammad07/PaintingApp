#ifndef COUNTERWIDGET_H
#define COUNTERWIDGET_H

#include <QWidget>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QEasingCurve>

class CounterWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal animationProgress READ animationProgress WRITE setAnimationProgress)
    Q_PROPERTY(qreal scaleFactor READ scaleFactor WRITE setScaleFactor)

public:
    explicit CounterWidget(QWidget *parent = nullptr);
    ~CounterWidget();

    // Public API
    void increment();
    void decrement();
    void reset();
    void setValue(int value);
    int value() const { return m_value; }
    
    // Animation control
    void setAnimationEnabled(bool enabled);
    void setAnimationSpeed(int ms);
    void setVisualEffectsEnabled(bool enabled);
    
    // Style
    void setBackgroundColor(const QColor &color);
    void setTextColor(const QColor &color);
    void setCircleColorPositive(const QColor &color);
    void setCircleColorNegative(const QColor &color);
    void setCircleColorZero(const QColor &color);
    
    // Size hints
    QSize minimumSizeHint() const override { return QSize(150, 150); }
    QSize sizeHint() const override { return QSize(200, 200); }

signals:
    void valueChanged(int value);
    void animationStarted();
    void animationFinished();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private slots:
    void onAnimationFinished();

private:
    // Value and state
    int m_value;
    int m_targetValue;
    bool m_isHovered;
    bool m_isPressed;
    QPoint m_pressPos;
    
    // Animation
    QPropertyAnimation *m_valueAnimation;
    QPropertyAnimation *m_pulseAnimation;
    QSequentialAnimationGroup *m_animationGroup;
    bool m_animationEnabled;
    qreal m_animationProgress;
    
    // Visual properties
    QColor m_backgroundColor;
    QColor m_textColor;
    QColor m_circleColorPositive;
    QColor m_circleColorNegative;
    QColor m_circleColorZero;
    QColor m_highlightColor;
    
    // Effects
    bool m_visualEffectsEnabled;
    qreal m_scaleFactor;
    qreal m_rotationAngle;
    qreal m_glowIntensity;
    
    // Helper methods
    void initializeAnimations();
    void updateVisualProperties();
    void animateValueChange(int from, int to);
    void pulseAnimation();
    void drawBackground(QPainter &painter);
    void drawCircle(QPainter &painter);
    void drawText(QPainter &painter);
    void drawEffects(QPainter &painter);
    
    // Property getters/setters
    qreal animationProgress() const { return m_animationProgress; }
    void setAnimationProgress(qreal progress);
    
    qreal scaleFactor() const { return m_scaleFactor; }
    void setScaleFactor(qreal factor) { m_scaleFactor = factor; update(); }
};

#endif // COUNTERWIDGET_H