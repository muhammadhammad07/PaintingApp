#ifndef REDCIRCLEWIDGET_H
#define REDCIRCLEWIDGET_H

#include <QWidget>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>

class RedCircleWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QColor circleColor READ circleColor WRITE setCircleColor NOTIFY colorChanged)
    Q_PROPERTY(qreal circleSize READ circleSize WRITE setCircleSize)
    Q_PROPERTY(qreal rotationAngle READ rotationAngle WRITE setRotationAngle)

public:
    enum ColorMode { Fixed, Random, Gradient, Animated };
    
    explicit RedCircleWidget(QWidget *parent = nullptr);
    ~RedCircleWidget();
    
    // Public API
    void setColorMode(ColorMode mode);
    void setFixedColor(const QColor &color);
    void setRandomColors(const QVector<QColor> &colors);
    void setGradientColors(const QColor &start, const QColor &end);
    void setAnimationSpeed(int ms);
    void setPulseEnabled(bool enabled);
    void setRotationEnabled(bool enabled);
    void setInteractive(bool enabled);
    void setCircleColor(const QColor& color);
    void setCircleSize(qreal size);
    void setRotationAngle(qreal angle);
    
    // Getters
    QColor circleColor() const { return m_circleColor; }
    qreal circleSize() const { return m_circleSize; }
    qreal rotationAngle() const { return m_rotationAngle; }
    ColorMode colorMode() const { return m_colorMode; }
    
    // Size hints
    QSize minimumSizeHint() const override { return QSize(100, 100); }
    QSize sizeHint() const override { return QSize(200, 200); }

signals:
    void colorChanged(const QColor &color);
    void clicked();
    void doubleClicked();
    void hoverStateChanged(bool hovered);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void animateColor();
    void animatePulse();
    void animateRotation();

private:
    // Color properties
    QColor m_circleColor;
    ColorMode m_colorMode;
    QVector<QColor> m_randomColors;
    QColor m_gradientStart;
    QColor m_gradientEnd;
    int m_currentColorIndex;
    
    // Animation properties
    qreal m_circleSize;
    qreal m_targetSize;
    qreal m_rotationAngle;
    qreal m_pulsePhase;
    bool m_isHovered;
    bool m_isPressed;
    bool m_pulseEnabled;
    bool m_rotationEnabled;
    bool m_interactive;
    
    // Animations
    QPropertyAnimation *m_colorAnimation;
    QPropertyAnimation *m_sizeAnimation;
    QPropertyAnimation *m_rotationAnimation;
    QSequentialAnimationGroup *m_clickAnimation;
    QTimer *m_colorTimer;
    QTimer *m_pulseTimer;
    QTimer *m_rotationTimer;
    
    // Helper methods
    void initializeAnimations();
    void initializeColors();
    QColor getNextColor() const;
    QBrush getCurrentBrush() const;
    void startClickAnimation();
    void updateVisualState();
    void drawCircle(QPainter &painter);
    void drawBackground(QPainter &painter);
    void drawText(QPainter &painter);
    void drawEffects(QPainter &painter);
};

#endif // REDCIRCLEWIDGET_H