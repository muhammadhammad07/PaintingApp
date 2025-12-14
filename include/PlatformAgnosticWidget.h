// PlatformAgnosticWidget.h
#ifndef PLATFORMAGNOSTICWIDGET_H
#define PLATFORMAGNOSTICWIDGET_H

#include <QWidget>
#include <QVector>
#include <QPoint>
#include <QColor>
#include <QTimer>

class PlatformAgnosticWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PlatformAgnosticWidget(QWidget *parent = nullptr);
    ~PlatformAgnosticWidget();

    // Public API
    void clearPoints();
    void setPointSize(int size);
    void setAnimationEnabled(bool enabled);
    void savePoints(const QString &filename);
    void loadPoints(const QString &filename);
    
    // Utility
    int pointCount() const { return m_points.size(); }
    QSize sizeHint() const override { return QSize(600, 500); }
    QSize minimumSizeHint() const override { return QSize(300, 250); }

signals:
    void pointAdded(const QPoint &point);
    void pointCountChanged(int count);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void tabletEvent(QTabletEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private slots:
    void animatePoints();

private:
    struct PointData {
        QPointF position;
        QColor color;
        qreal size;
        qreal opacity;
        qreal velocityX;
        qreal velocityY;
        qreal life;
    };

    QVector<PointData> m_points;
    QVector<QPointF> m_trailPoints;
    QColor m_currentColor;
    QTimer *m_animationTimer;
    bool m_isDrawing;
    bool m_animationEnabled;
    int m_pointSize;
    qreal m_zoom;
    QPointF m_panOffset;
    QPoint m_lastMousePos;
    
    void initializeColors();
    QColor getRandomColor() const;
    void addPoint(const QPoint &pos, qreal pressure = 1.0);
    void drawGrid(QPainter &painter);
    void drawInfoText(QPainter &painter);
    void applyTransformations(QPainter &painter);
};

#endif // PLATFORMAGNOSTICWIDGET_H