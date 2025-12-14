// MainWindow.h
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTabWidget>
#include <QStatusBar>
#include <QMenuBar>
#include <QToolBar>
#include <QAction>
#include <QSplitter>
#include <QDockWidget>
#include <QSettings>
#include <QElapsedTimer>
#include <qlabel.h>

#include "OptimizedDrawingWidget.h"
#include "PlatformAgnosticWidget.h"
#include "CounterWidget.h"
#include "RedCircleWidget.h"
#include "EfficientWidget.h"
// REMOVE THIS LINE: #include "CountryDialog.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    // File actions
    void newDrawing();
    void openDrawing();
    void saveDrawing();
    void saveDrawingAs();
    void printDrawing();
    void exportToImage();
    
    // Edit actions
    void undo();
    void redo();
    void copy();
    void paste();
    void clearAll();
    
    // View actions
    void toggleToolbar();
    void toggleStatusbar();
    void toggleFullscreen();
    void zoomIn();
    void zoomOut();
    void resetZoom();
    
    // Settings actions
    void showPreferences();
    void toggleDarkMode();
    void toggleAntialiasing();
    
    // Help actions
    void showAbout();
    void showHelp();
    void showShortcuts();
    
    // Drawing stats
    void updateDrawingStats(const QString &stats);
    void updatePerformanceStats(qint64 paintTime, int paintEvents);

    
    // Tool actions
    void setToolPen();
    void setToolLine();
    void setToolRectangle();
    void setToolEllipse();
    void setToolEraser();

private:
    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupStatusBar();
    void setupDockWidgets();
    void setupConnections();
    
    void loadSettings();
    void saveSettings();
    void applyStyle();
    
    // Main widgets
    QTabWidget *m_tabWidget;
    OptimizedDrawingWidget *m_drawingWidget;
    PlatformAgnosticWidget *m_platformWidget;
    CounterWidget *m_counterWidget;
    RedCircleWidget *m_redCircleWidget;
    EfficientWidget *m_efficientWidget;
    // REMOVE THIS LINE: CountryDialog *m_countryDialog;
    
    // UI components
    QToolBar *m_mainToolbar;
    QStatusBar *m_statusBar;
    
    // Stats
    QLabel *m_statsLabel;
    QLabel *m_perfLabel;
    QLabel *m_memoryLabel;
    QElapsedTimer m_uptimeTimer;
    
    // Settings
    QSettings m_settings;
    QString m_currentFile;
    qreal m_zoomFactor;
    bool m_darkMode;
    bool m_fullscreen;
    
    // Actions
    QAction *m_newAction;
    QAction *m_openAction;
    QAction *m_saveAction;
    QAction *m_saveAsAction;
    QAction *m_printAction;
    QAction *m_exportAction;
    QAction *m_exitAction;
    QAction *m_undoAction;
    QAction *m_redoAction;
    QAction *m_cutAction;
    QAction *m_copyAction;
    QAction *m_pasteAction;
    QAction *m_clearAction;
    QAction *m_toolbarAction;
    QAction *m_statusbarAction;
    QAction *m_zoomInAction;
    QAction *m_zoomOutAction;
    QAction *m_resetZoomAction;
    QAction *m_fullscreenAction;
    QAction *m_prefsAction;
    QAction *m_darkModeAction;
    QAction *m_antialiasAction;
    QAction *m_helpAction;
    QAction *m_shortcutsAction;
    QAction *m_aboutAction;
};

#endif // MAINWINDOW_H