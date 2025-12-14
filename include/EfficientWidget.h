#ifndef EFFICIENTWIDGET_H
#define EFFICIENTWIDGET_H

#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QVector>
#include <QThread>
#include <QMutex>

class EfficientWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int targetFPS READ targetFPS WRITE setTargetFPS)
    Q_PROPERTY(int particleCount READ particleCount WRITE setParticleCount)

public:
    explicit EfficientWidget(QWidget *parent = nullptr);
    ~EfficientWidget();

    // Public API
    void startAnimation();
    void stopAnimation();
    void setTargetFPS(int fps);
    void setParticleCount(int count);
    void setOptimizationsEnabled(bool enabled);
    void setRenderMode(int mode); // 0=Immediate, 1=Cached, 2=Threaded
    void resetStatistics();
    
    // Getters
    int targetFPS() const { return m_targetFPS; }
    int particleCount() const { return m_particleCount; }
    bool isAnimating() const { return m_animationTimer->isActive(); }
    int currentFPS() const { return m_currentFPS; }
    qint64 averageFrameTime() const { return m_averageFrameTime; }
    
    // Size hints
    QSize minimumSizeHint() const override { return QSize(300, 200); }
    QSize sizeHint() const override { return QSize(500, 400); }

signals:
    void statsUpdated(const QString &stats);
    void performanceAlert(qint64 frameTime);
    void startThreadedUpdate();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private slots:
    void updateParticles();
    void updateStatistics();

private:
    struct Particle {
        QPointF position;
        QPointF velocity;
        QColor color;
        float size;
        float life;
        float age;
        int type; // 0=normal, 1=attractor, 2=repeller
        
        QRectF boundingRect() const {
            return QRectF(position.x() - size, position.y() - size,
                         size * 2, size * 2);
        }
    };
    
    struct OptimizationState {
        bool dirtyRegionsEnabled;
        bool doubleBufferingEnabled;
        bool threadedUpdates;
        int renderMode;
        QPixmap cacheBuffer;
        QRect dirtyRect;
        int frameCount;
        qint64 totalFrameTime;
        qint64 lastFrameTime;
    };
    
    // Particles
    QVector<Particle> m_particles;
    QVector<QPointF> m_attractors;
    QVector<QPointF> m_repellers;
    
    // Timers
    QTimer *m_animationTimer;
    QTimer *m_statsTimer;
    QElapsedTimer m_frameTimer;
    
    // Optimization
    OptimizationState m_optimization;
    bool m_optimizationsEnabled;
    int m_targetFPS;
    int m_currentFPS;
    qint64 m_averageFrameTime;
    int m_particleCount;
    
    // Threading
    QThread *m_updateThread;
    QMutex m_particleMutex;
    bool m_threadRunning;
    
    // Helper methods
    void initializeParticles();
    void initializeOptimizations();
    void updateParticle(Particle &particle, qreal deltaTime);
    void applyForces(Particle &particle);
    void handleCollisions(Particle &particle);
    void recycleParticle(Particle &particle);
    void drawParticles(QPainter &painter);
    void drawBackground(QPainter &painter);
    void drawStatistics(QPainter &painter);
    void drawGrid(QPainter &painter);
    void drawForceFields(QPainter &painter);
    void updateCacheBuffer();
    void threadedUpdate();
    void calculateDirtyRegion();
};

#endif // EFFICIENTWIDGET_H