#ifndef OPTIMIZEDDRAWINGWIDGET_H
#define OPTIMIZEDDRAWINGWIDGET_H

#include <QSettings>
#include <QMimeData>
#include <QCloseEvent>
#include <QWidget>
#include <QPixmap>
#include <QVector>
#include <QPoint>
#include <QColor>
#include <QRect>
#include <QElapsedTimer>
#include <QStack>
#include <QJsonObject>

class OptimizedDrawingWidget : public QWidget
{
    Q_OBJECT

public:
    enum Tool { Pen, Line, Rectangle, Ellipse, Eraser, Text };
    enum RenderMode { Immediate, Buffered, Cached };

    explicit OptimizedDrawingWidget(QWidget *parent = nullptr);
    ~OptimizedDrawingWidget();

    // Tool control
    void setTool(Tool tool);
    void setColor(const QColor &color);
    void setThickness(int thickness);
    void setFillEnabled(bool enabled);
    void setText(const QString &text);
    
    void clearLoadedImage();
    // Optimization control
    void setDirtyRegionsEnabled(bool enabled);
    void setDoubleBufferingEnabled(bool enabled);
    void setAntialiasingEnabled(bool enabled);
    void setRenderMode(RenderMode mode);
    void setZoom(qreal zoom);
    
    // File operations
    bool saveToFile(const QString &filename);
    bool loadFromFile(const QString &filename);
    bool exportToImage(const QString &filename, const char *format = "PNG");
    
    // Drawing operations
    void clear();
    void undo();
    void redo();
    void copyToClipboard();
    void pasteFromClipboard();
    
    // State queries
    bool isModified() const { return m_modified; }
    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    Tool currentTool() const { return m_currentTool; }
    QColor currentColor() const { return m_currentColor; }
    int currentThickness() const { return m_currentThickness; }
    bool isAntialiasingEnabled() const { return m_optimization.antialiasingEnabled; }
    qreal zoom() const { return m_zoom; }
    
    // Utility
    QPixmap toPixmap() const;
    QJsonObject toJson() const;
    bool fromJson(const QJsonObject &json);

signals:
    void statsUpdated(const QString &stats);
    void performanceStats(qint64 paintTime, int paintEvents);
    void modified(bool changed);
    void canUndoChanged(bool available);
    void canRedoChanged(bool available);
    void toolChanged(Tool tool);
    void colorChanged(const QColor &color);
    void thicknessChanged(int thickness);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    // Drawing objects
    struct DrawingObject {
        Tool tool = Pen;
        QVector<QPoint> points;
        QColor color = Qt::black;
        int thickness = 3;
        bool filled = false;
        QString text;
        
        QRect boundingRect() const;
        void draw(QPainter &painter, bool antialiasing) const;
        bool intersects(const QRect &rect) const;
        QJsonObject toJson() const;
        bool fromJson(const QJsonObject &json);
    };
    
    // Optimization state
    struct {
        bool dirtyRegionsEnabled = true;
        bool doubleBufferingEnabled = true;
        bool antialiasingEnabled = false;
        RenderMode renderMode = Buffered;
        QRect currentDirtyRect;
        QPixmap permanentBuffer;
        QPixmap tempBuffer;
        QPixmap cacheBuffer;
        int paintEventCount = 0;
        int totalPixelsPainted = 0;
        QElapsedTimer frameTimer;
        qint64 lastPaintTime = 0;
        qint64 totalPaintTime = 0;
        qint64 maxPaintTime = 0;
        qint64 minPaintTime = std::numeric_limits<qint64>::max();
    } m_optimization;

    // Drawing state
    QVector<DrawingObject> m_objects;
    QStack<QVector<DrawingObject>> m_undoStack;
    QStack<QVector<DrawingObject>> m_redoStack;
    DrawingObject m_currentObject;
    bool m_isDrawing = false;
    bool m_modified = false;
    Tool m_currentTool = Pen;
    QColor m_currentColor = Qt::black;
    int m_currentThickness = 3;
        QSettings m_settings;
    bool m_filled = false;
    QString m_currentText;
    QImage m_image;
    qreal m_zoom = 1.0;
    
    // Helper methods
    void initializeBuffers();
    void updatePermanentBuffer();
    void updateCacheBuffer();
    void drawToTempBuffer();
    void updateCursor();
    QRect calculateDirtyRect(const QPoint &from, const QPoint &to) const;
    void updateStats();
    void optimizedUpdate(const QRect &dirtyRect);
    void pushUndoState();
    void setModified(bool modified);
    void drawGrid(QPainter &painter);
 
    void drawDebugInfo(QPainter &painter, const QPaintEvent *event);
    void applyZoom(QPainter &painter);
    
    // File operations helpers
    void saveObjectsToJson(QJsonArray &array) const;
    bool loadObjectsFromJson(const QJsonArray &array);
    
    // Performance tracking
    void trackPerformance(qint64 paintTime);
};

#endif // OPTIMIZEDDRAWINGWIDGET_H