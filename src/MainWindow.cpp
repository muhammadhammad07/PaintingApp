#include "MainWindow.h"

#include <QApplication>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QTabWidget>
#include <QSplitter>
#include <QDockWidget>
#include <QPushButton>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QSlider>
#include <QLabel>
#include <QGroupBox>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QPrinter>
#include <QPrintDialog>
#include <QColorDialog>
#include <QInputDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QTimer>
#include <QDateTime>
#include <QProcess>
#include <QStyleFactory>
#include <QStandardPaths>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QShowEvent>
#include <QDebug>
#include <QPainter>
#include <QClipboard>
#include <QMimeData>
#include <QButtonGroup>
#include <QRadioButton>
#include <QPainter>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_settings(QStringLiteral("WidgetPractice"), QStringLiteral("WidgetDemo"))
    , m_currentFile(QStringLiteral(""))
    , m_zoomFactor(1.0)
    , m_darkMode(false)
    , m_fullscreen(false)
    , m_tabWidget(nullptr)
    , m_drawingWidget(nullptr)
    , m_platformWidget(nullptr)
    , m_counterWidget(nullptr)
    , m_redCircleWidget(nullptr)
    , m_efficientWidget(nullptr)
    , m_mainToolbar(nullptr)
    , m_statusBar(nullptr)
    , m_statsLabel(nullptr)
    , m_perfLabel(nullptr)
    , m_memoryLabel(nullptr)
    , m_undoAction(nullptr)
    , m_redoAction(nullptr)
    , m_saveAction(nullptr)
    , m_saveAsAction(nullptr)
    , m_printAction(nullptr)
{
    setWindowTitle(QStringLiteral("Painting App"));
    
    // Set window icon
    QIcon appIcon;
    // Note: You'll need to create actual icon files or remove this
     appIcon = QIcon(QStringLiteral(":/icons/app_icon.png"));


    
    // Set minimum size
    setMinimumSize(800, 600);
    
    // Enable high DPI scaling
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    MainWindow::setWindowIcon(appIcon);
    // Load settings
    loadSettings();
    
    // Setup UI
    setupUI();
    setupMenuBar();
    setupToolBar();
    setupStatusBar();
    setupDockWidgets();
    setupConnections();
    
    // Apply style
    applyStyle();
    
    // Start uptime timer
    m_uptimeTimer.start();
    
    // Update memory usage periodically
    QTimer *memoryTimer = new QTimer(this);
    connect(memoryTimer, &QTimer::timeout, this, [this]() {
#ifdef Q_OS_WIN
        PROCESS_MEMORY_COUNTERS memCounter;
        if (GetProcessMemoryInfo(GetCurrentProcess(), &memCounter, sizeof(memCounter))) {
            double memMB = memCounter.WorkingSetSize / (1024.0 * 1024.0);
            m_memoryLabel->setText(QString(QStringLiteral("Memory: %1 MB")).arg(memMB, 0, 'f', 1));
        }
#endif
    });
    memoryTimer->start(5000); // Update every 5 seconds
    
    // Restore geometry
    if (m_settings.contains(QStringLiteral("geometry"))) {
        restoreGeometry(m_settings.value(QStringLiteral("geometry")).toByteArray());
    }
    if (m_settings.contains(QStringLiteral("windowState"))) {
        restoreState(m_settings.value(QStringLiteral("windowState")).toByteArray());
    }
}

MainWindow::~MainWindow()
{
    saveSettings();
}

void MainWindow::setupUI()
{
    // Create central widget with tabs
    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);
    
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    
    // Create tab widget
    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabPosition(QTabWidget::North);
    m_tabWidget->setMovable(true);
    m_tabWidget->setTabsClosable(false);
    
    // Create drawing widget
    m_drawingWidget = new OptimizedDrawingWidget();
    m_drawingWidget->setWindowIcon(QIcon(QStringLiteral(":/icons/draw_icon.png")));
    m_tabWidget->addTab(m_drawingWidget, QStringLiteral("Drawing"));
    
    // Create platform widget
    m_platformWidget = new PlatformAgnosticWidget();
    m_platformWidget->setWindowIcon(QIcon(QStringLiteral(":/icons/platform_icon.png")));
    m_tabWidget->addTab(m_platformWidget, QStringLiteral("Platform"));
    
    // Create widgets demo tab
    QWidget *widgetsTab = new QWidget();
    QGridLayout *widgetsLayout = new QGridLayout(widgetsTab);
    
    m_counterWidget = new CounterWidget();
    m_redCircleWidget = new RedCircleWidget();
    m_efficientWidget = new EfficientWidget();
    
    // Create control panel for counter widget
    QGroupBox *counterGroup = new QGroupBox(QStringLiteral("Counter Widget"));
    QVBoxLayout *counterLayout = new QVBoxLayout(counterGroup);
    
    QPushButton *incButton = new QPushButton(QStringLiteral("Increment"));
    QPushButton *decButton = new QPushButton(QStringLiteral("Decrement"));
    QPushButton *resetButton = new QPushButton(QStringLiteral("Reset"));
    
    counterLayout->addWidget(m_counterWidget);
    counterLayout->addWidget(incButton);
    counterLayout->addWidget(decButton);
    counterLayout->addWidget(resetButton);
    
    connect(incButton, &QPushButton::clicked, m_counterWidget, &CounterWidget::increment);
    connect(decButton, &QPushButton::clicked, m_counterWidget, &CounterWidget::decrement);
    connect(resetButton, &QPushButton::clicked, m_counterWidget, &CounterWidget::reset);
    
    // Create control panel for red circle
    QGroupBox *circleGroup = new QGroupBox(QStringLiteral("Interactive Circle"));
    QVBoxLayout *circleLayout = new QVBoxLayout(circleGroup);
    
    QLabel *circleInfo = new QLabel(QStringLiteral("Click the circle to cycle through colors"));
    circleInfo->setAlignment(Qt::AlignCenter);
    circleLayout->addWidget(circleInfo);
    circleLayout->addWidget(m_redCircleWidget);
    
    // Efficient widget group
    QGroupBox *efficientGroup = new QGroupBox(QStringLiteral("Efficient Updates"));
    QVBoxLayout *efficientLayout = new QVBoxLayout(efficientGroup);
    
    QLabel *efficientInfo = new QLabel(QStringLiteral("Demonstrates optimized painting techniques"));
    efficientInfo->setAlignment(Qt::AlignCenter);
    efficientLayout->addWidget(efficientInfo);
    efficientLayout->addWidget(m_efficientWidget);
    
    // Arrange widgets in grid
    widgetsLayout->addWidget(counterGroup, 0, 0);
    widgetsLayout->addWidget(circleGroup, 0, 1);
    widgetsLayout->addWidget(efficientGroup, 1, 0, 1, 2);
    widgetsTab->setWindowIcon(QIcon(QStringLiteral(":/icons/widgets_icon.png")));
    m_tabWidget->addTab(widgetsTab, QStringLiteral("Widget Demos"));
    
    
    // Country dialog tab
    mainLayout->addWidget(m_tabWidget);
    
    // Create drawing controls dock
    QDockWidget *drawingControlsDock = new QDockWidget(QStringLiteral("Drawing Controls"), this);
    drawingControlsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    
    QWidget *drawingControls = new QWidget();
    QVBoxLayout *controlsLayout = new QVBoxLayout(drawingControls);
    
    // Tool selection
    QGroupBox *toolGroup = new QGroupBox(QStringLiteral("Tools"));
    QVBoxLayout *toolLayout = new QVBoxLayout(toolGroup);
    
    QPushButton *penButton = new QPushButton(QStringLiteral("Pen"));
    QPushButton *lineButton = new QPushButton(QStringLiteral("Line"));
    QPushButton *rectButton = new QPushButton(QStringLiteral("Rectangle"));
    QPushButton *ellipseButton = new QPushButton(QStringLiteral("Ellipse"));
    QPushButton *eraserButton = new QPushButton(QStringLiteral("Eraser"));
    
    penButton->setCheckable(true);
    lineButton->setCheckable(true);
    rectButton->setCheckable(true);
    ellipseButton->setCheckable(true);
    eraserButton->setCheckable(true);
    
    penButton->setChecked(true);
    
    toolLayout->addWidget(penButton);
    toolLayout->addWidget(lineButton);
    toolLayout->addWidget(rectButton);
    toolLayout->addWidget(ellipseButton);
    toolLayout->addWidget(eraserButton);
    toolLayout->addStretch();
    
    // Color selection
    QGroupBox *colorGroup = new QGroupBox(QStringLiteral("Colors"));
    QGridLayout *colorLayout = new QGridLayout(colorGroup);
    
    QPushButton *colorButtons[16];
    QColor colors[] = {
        Qt::black, Qt::white, Qt::red, Qt::green,
        Qt::blue, Qt::yellow, Qt::cyan, Qt::magenta,
        Qt::darkRed, Qt::darkGreen, Qt::darkBlue, Qt::darkYellow,
        Qt::gray, Qt::darkGray, Qt::lightGray, QColor(255, 165, 0) // Orange
    };
    
    for (int i = 0; i < 16; ++i) {
        colorButtons[i] = new QPushButton();
        colorButtons[i]->setFixedSize(30, 30);
        colorButtons[i]->setStyleSheet(QString(QStringLiteral("background-color: %1; border: 1px solid gray;"))
                                        .arg(colors[i].name()));
        colorLayout->addWidget(colorButtons[i], i / 4, i % 4);
    }
    
    // Thickness control
    QGroupBox *thicknessGroup = new QGroupBox(QStringLiteral("Thickness"));
    QVBoxLayout *thicknessLayout = new QVBoxLayout(thicknessGroup);
    
    QSlider *thicknessSlider = new QSlider(Qt::Horizontal);
    thicknessSlider->setRange(1, 50);
    thicknessSlider->setValue(3);
    
    thicknessLayout->addWidget(thicknessSlider);
    
    // Optimization controls
    QGroupBox *optimizationGroup = new QGroupBox(QStringLiteral("Optimizations"));
    QVBoxLayout *optimizationLayout = new QVBoxLayout(optimizationGroup);
    
    QCheckBox *dirtyRegionsCheck = new QCheckBox(QStringLiteral("Dirty Regions"));
    dirtyRegionsCheck->setChecked(true);
    QCheckBox *doubleBufferCheck = new QCheckBox(QStringLiteral("Double Buffering"));
    doubleBufferCheck->setChecked(true);
    QCheckBox *antialiasCheck = new QCheckBox(QStringLiteral("Antialiasing"));
    antialiasCheck->setChecked(false);
    
    optimizationLayout->addWidget(dirtyRegionsCheck);
    optimizationLayout->addWidget(doubleBufferCheck);
    optimizationLayout->addWidget(antialiasCheck);
    
    // Assemble controls
    controlsLayout->addWidget(toolGroup);
    controlsLayout->addWidget(colorGroup);
    controlsLayout->addWidget(thicknessGroup);
    controlsLayout->addWidget(optimizationGroup);
    controlsLayout->addStretch();
    
    drawingControlsDock->setWidget(drawingControls);
    addDockWidget(Qt::LeftDockWidgetArea, drawingControlsDock);
    
    // Connect controls
    connect(penButton, &QPushButton::clicked, this, &MainWindow::setToolPen);
    connect(lineButton, &QPushButton::clicked, this, &MainWindow::setToolLine);
    connect(rectButton, &QPushButton::clicked, this, &MainWindow::setToolRectangle);
    connect(ellipseButton, &QPushButton::clicked, this, &MainWindow::setToolEllipse);
    connect(eraserButton, &QPushButton::clicked, this, &MainWindow::setToolEraser);
    
    connect(thicknessSlider, &QSlider::valueChanged, m_drawingWidget, &OptimizedDrawingWidget::setThickness);
    connect(dirtyRegionsCheck, &QCheckBox::toggled, m_drawingWidget, &OptimizedDrawingWidget::setDirtyRegionsEnabled);
    connect(doubleBufferCheck, &QCheckBox::toggled, m_drawingWidget, &OptimizedDrawingWidget::setDoubleBufferingEnabled);
    connect(antialiasCheck, &QCheckBox::toggled, m_drawingWidget, &OptimizedDrawingWidget::setAntialiasingEnabled);
    
    // Connect color buttons
    for (int i = 0; i < 16; ++i) {
        connect(colorButtons[i], &QPushButton::clicked, [this, colors, i]() {
            m_drawingWidget->setColor(colors[i]);
        });
    }
    
    // Connect drawing widget signals
    connect(m_drawingWidget, &OptimizedDrawingWidget::statsUpdated, this, &MainWindow::updateDrawingStats);
    connect(m_drawingWidget, &OptimizedDrawingWidget::performanceStats, this, &MainWindow::updatePerformanceStats);
}

void MainWindow::setupMenuBar()
{
    QMenuBar *menuBar = this->menuBar();
    
    // File menu
    QMenu *fileMenu = menuBar->addMenu(QStringLiteral("&File"));
    
    m_newAction = fileMenu->addAction(QStringLiteral("&New"), this, &MainWindow::newDrawing, QKeySequence::New);
    m_openAction = fileMenu->addAction(QStringLiteral("&Open..."), this, &MainWindow::openDrawing, QKeySequence::Open);
    m_saveAction = fileMenu->addAction(QStringLiteral("&Save"), this, &MainWindow::saveDrawing, QKeySequence::Save);
    m_saveAsAction = fileMenu->addAction(QStringLiteral("Save &As..."), this, &MainWindow::saveDrawingAs, QKeySequence::SaveAs);
    fileMenu->addSeparator();
    m_printAction = fileMenu->addAction(QStringLiteral("&Print..."), this, &MainWindow::printDrawing, QKeySequence::Print);
    m_exportAction = fileMenu->addAction(QStringLiteral("&Export to Image..."), this, &MainWindow::exportToImage);
    fileMenu->addSeparator();
    m_exitAction = fileMenu->addAction(QStringLiteral("E&xit"), this, &QWidget::close, QKeySequence::Quit);
    
    // Edit menu
    QMenu *editMenu = menuBar->addMenu(QStringLiteral("&Edit"));
    
    m_undoAction = editMenu->addAction(QStringLiteral("&Undo"), this, &MainWindow::undo, QKeySequence::Undo);
    m_redoAction = editMenu->addAction(QStringLiteral("&Redo"), this, &MainWindow::redo, QKeySequence::Redo);
    editMenu->addSeparator();
    m_cutAction = editMenu->addAction(QStringLiteral("Cu&t"), this, &MainWindow::copy, QKeySequence::Cut);
    m_copyAction = editMenu->addAction(QStringLiteral("&Copy"), this, &MainWindow::copy, QKeySequence::Copy);
    m_pasteAction = editMenu->addAction(QStringLiteral("&Paste"), this, &MainWindow::paste, QKeySequence::Paste);
    editMenu->addSeparator();
    m_clearAction = editMenu->addAction(QStringLiteral("&Clear All"), this, &MainWindow::clearAll);
    
    // View menu
    QMenu *viewMenu = menuBar->addMenu(QStringLiteral("&View"));
    
    m_toolbarAction = viewMenu->addAction(QStringLiteral("&Toolbar"), this, &MainWindow::toggleToolbar);
    m_toolbarAction->setCheckable(true);
    m_toolbarAction->setChecked(true);
    
    m_statusbarAction = viewMenu->addAction(QStringLiteral("&Status Bar"), this, &MainWindow::toggleStatusbar);
    m_statusbarAction->setCheckable(true);
    m_statusbarAction->setChecked(true);
    
    viewMenu->addSeparator();
    m_zoomInAction = viewMenu->addAction(QStringLiteral("Zoom &In"), this, &MainWindow::zoomIn, QKeySequence::ZoomIn);
    m_zoomOutAction = viewMenu->addAction(QStringLiteral("Zoom &Out"), this, &MainWindow::zoomOut, QKeySequence::ZoomOut);
    m_resetZoomAction = viewMenu->addAction(QStringLiteral("&Reset Zoom"), this, &MainWindow::resetZoom);
    viewMenu->addSeparator();
    m_fullscreenAction = viewMenu->addAction(QStringLiteral("&Full Screen"), this, &MainWindow::toggleFullscreen, QKeySequence::FullScreen);
    m_fullscreenAction->setCheckable(true);
    
    // Settings menu
    QMenu *settingsMenu = menuBar->addMenu(QStringLiteral("&Settings"));
    
    m_prefsAction = settingsMenu->addAction(QStringLiteral("&Preferences..."), this, &MainWindow::showPreferences);
    settingsMenu->addSeparator();
    m_darkModeAction = settingsMenu->addAction(QStringLiteral("&Dark Mode"), this, &MainWindow::toggleDarkMode);
    m_darkModeAction->setCheckable(true);
    m_darkModeAction->setChecked(m_darkMode);
    m_antialiasAction = settingsMenu->addAction(QStringLiteral("&Antialiasing"), this, &MainWindow::toggleAntialiasing);
    m_antialiasAction->setCheckable(true);
    
    // Help menu
    QMenu *helpMenu = menuBar->addMenu(QStringLiteral("&Help"));
    
    m_helpAction = helpMenu->addAction(QStringLiteral("&Help Contents"), this, &MainWindow::showHelp);
    m_shortcutsAction = helpMenu->addAction(QStringLiteral("&Keyboard Shortcuts"), this, &MainWindow::showShortcuts);
    helpMenu->addSeparator();
    m_aboutAction = helpMenu->addAction(QStringLiteral("&About"), this, &MainWindow::showAbout);
    
    m_undoAction->setIcon(QIcon(QStringLiteral(":/icons/undo_icon.png")));
    m_redoAction->setIcon(QIcon(QStringLiteral(":/icons/redo_icon.png")));
     m_saveAction->setIcon(QIcon(QStringLiteral(":/icons/save_icon.png")));  
     m_saveAsAction->setIcon(QIcon(QStringLiteral(":/icons/save_icon.png")));
     m_printAction->setIcon(QIcon(QStringLiteral(":/icons/print_icon.png")));
     m_exportAction->setIcon(QIcon(QStringLiteral(":/icons/export_icon.png")));
     m_newAction->setIcon(QIcon(QStringLiteral(":/icons/new_icon.png")));
     m_openAction->setIcon(QIcon(QStringLiteral(":/icons/open_icon.png")));
    // Connect actions
    connect(m_drawingWidget, &OptimizedDrawingWidget::canUndoChanged, m_undoAction, &QAction::setEnabled);
    connect(m_drawingWidget, &OptimizedDrawingWidget::canRedoChanged, m_redoAction, &QAction::setEnabled);
}

void MainWindow::setupToolBar()
{
    m_mainToolbar = addToolBar(QStringLiteral("Main Toolbar"));
    m_mainToolbar->setFloatable(false);
    m_mainToolbar->setMovable(false);
    
    // Add actions to toolbar
    m_mainToolbar->addAction(m_newAction);
    m_mainToolbar->addAction(m_openAction);
    m_mainToolbar->addAction(m_saveAction);
    m_mainToolbar->addSeparator();
    m_mainToolbar->addAction(m_undoAction);
    m_mainToolbar->addAction(m_redoAction);
    m_mainToolbar->addSeparator();
    m_mainToolbar->addAction(m_printAction);
    m_mainToolbar->addAction(m_exportAction);
}

void MainWindow::setupStatusBar()
{
    m_statusBar = statusBar();
    
    m_statsLabel = new QLabel(QStringLiteral("Ready"));
    m_perfLabel = new QLabel(QStringLiteral("Performance: N/A"));
    m_memoryLabel = new QLabel(QStringLiteral("Memory: N/A"));
    
    m_statusBar->addWidget(m_statsLabel, 1);
    m_statusBar->addPermanentWidget(m_perfLabel);
    m_statusBar->addPermanentWidget(m_memoryLabel);
}

void MainWindow::setupDockWidgets()
{
    // Additional dock widgets can be added here
}

void MainWindow::setupConnections()
{
    // Tab changed
    connect(m_tabWidget, &QTabWidget::currentChanged, [this](int index) {
        QString tabName = m_tabWidget->tabText(index);
        m_statusBar->showMessage(QString(QStringLiteral("Switched to: %1")).arg(tabName), 2000);
    });
    
    // Update window title when drawing changes
    connect(m_drawingWidget, &OptimizedDrawingWidget::modified, [this](bool modified) {
        QString title = QStringLiteral("Widget Practice Pro");
        if (!m_currentFile.isEmpty()) {
            title = m_currentFile + QStringLiteral(" - ") + title;
        }
        if (modified) {
            title = QStringLiteral("*") + title;
        }
        setWindowTitle(title);
    });
}

void MainWindow::loadSettings()
{
    m_darkMode = m_settings.value(QStringLiteral("darkMode"), false).toBool();
    m_zoomFactor = m_settings.value(QStringLiteral("zoomFactor"), 1.0).toReal();
}

void MainWindow::saveSettings()
{
    m_settings.setValue(QStringLiteral("geometry"), saveGeometry());
    m_settings.setValue(QStringLiteral("windowState"), saveState());
    m_settings.setValue(QStringLiteral("darkMode"), m_darkMode);
    m_settings.setValue(QStringLiteral("zoomFactor"), m_zoomFactor);
}

void MainWindow::applyStyle()
{
    if (m_darkMode) {
        // Apply dark theme
        QPalette darkPalette;
        darkPalette.setColor(QPalette::Window, QColor(53, 53, 53));
        darkPalette.setColor(QPalette::WindowText, Qt::white);
        darkPalette.setColor(QPalette::Base, QColor(25, 25, 25));
        darkPalette.setColor(QPalette::AlternateBase, QColor(53, 53, 53));
        darkPalette.setColor(QPalette::ToolTipBase, Qt::white);
        darkPalette.setColor(QPalette::ToolTipText, Qt::white);
        darkPalette.setColor(QPalette::Text, Qt::white);
        darkPalette.setColor(QPalette::Button, QColor(53, 53, 53));
        darkPalette.setColor(QPalette::ButtonText, Qt::white);
        darkPalette.setColor(QPalette::BrightText, Qt::red);
        darkPalette.setColor(QPalette::Link, QColor(42, 130, 218));
        darkPalette.setColor(QPalette::Highlight, QColor(42, 130, 218));
        darkPalette.setColor(QPalette::HighlightedText, Qt::black);
        
        QApplication::setPalette(darkPalette);
        
        // Additional dark style sheet
        QString darkStyle = QStringLiteral(
            "QToolTip { color: #ffffff; background-color: #2a82da; border: 1px solid white; }"
            "QGroupBox { color: white; border: 1px solid gray; border-radius: 3px; margin-top: 10px; }"
            "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px 0 5px; }"
            "QTabWidget::pane { border: 1px solid #444444; background-color: #353535; }"
            "QTabBar::tab { background-color: #353535; color: white; padding: 8px; }"
            "QTabBar::tab:selected { background-color: #2a82da; }"
            "QTabBar::tab:hover { background-color: #505050; }"
        );
        setStyleSheet(darkStyle);
    } else {
        // Apply light theme
        QApplication::setPalette(QApplication::style()->standardPalette());
        setStyleSheet(QStringLiteral(""));
    }
}

// ==================== File Actions ====================

void MainWindow::newDrawing()
{
    if (m_drawingWidget->isModified()) {
        QMessageBox::StandardButton reply = QMessageBox::question(this, QStringLiteral("New Drawing"),
            QStringLiteral("Current drawing has been modified. Save changes?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        
        if (reply == QMessageBox::Save) {
            saveDrawing();
        } else if (reply == QMessageBox::Cancel) {
            return;
        }
    }
    
    m_drawingWidget->clear();
    m_currentFile = QStringLiteral("");
    emit m_drawingWidget->modified(false);
}

// void MainWindow::openDrawing()
// {
//     QString fileName = QFileDialog::getOpenFileName(this, QStringLiteral("Open Drawing"),
//         QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
//         QStringLiteral("Drawing Files (*.drw);;All Files (*)"));
    
//     if (!fileName.isEmpty()) {
//         if (m_drawingWidget->loadFromFile(fileName)) {
//             m_currentFile = fileName;
//             m_statusBar->showMessage(QString(QStringLiteral("Loaded: %1")).arg(fileName), 3000);
//         } else {
//             QMessageBox::critical(this, QStringLiteral("Error"), QStringLiteral("Failed to load drawing file."));
//         }
//     }
// }

void MainWindow::openDrawing()
{
    QString fileName = QFileDialog::getOpenFileName(this, QStringLiteral("Open Drawing"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        QStringLiteral("Drawing Files (*.drw);;All Files (*)"));
    
    qDebug() << "=== DEBUG: Open Drawing ===";
    qDebug() << "Selected file:" << fileName;
    
    if (!fileName.isEmpty()) {
        qDebug() << "File selected, checking drawing widget...";
        
        if (m_drawingWidget) {
            qDebug() << "Drawing widget exists, calling loadFromFile...";
            bool success = m_drawingWidget->loadFromFile(fileName);
            qDebug() << "loadFromFile returned:" << success;
            
            if (success) {
                m_currentFile = fileName;
                m_statusBar->showMessage(QString(QStringLiteral("Loaded: %1")).arg(fileName), 3000);
                qDebug() << "File loaded successfully!";
            } else {
                QMessageBox::critical(this, QStringLiteral("Error"), 
                    QStringLiteral("Failed to load drawing file."));
                qDebug() << "File load failed!";
            }
        } else {
            qDebug() << "ERROR: m_drawingWidget is null!";
            QMessageBox::critical(this, QStringLiteral("Error"), 
                QStringLiteral("Drawing widget not initialized."));
        }
    } else {
        qDebug() << "No file selected";
    }
    qDebug() << "=== END DEBUG ===";
}

// void MainWindow::saveDrawing()
// {
//     if (m_currentFile.isEmpty()) {
//         saveDrawingAs();
//     } else {
//         if (m_drawingWidget->saveToFile(m_currentFile)) {
//             emit m_drawingWidget->modified(false);
//             m_statusBar->showMessage(QString(QStringLiteral("Saved: %1")).arg(m_currentFile), 3000);
//         } else {
//             QMessageBox::critical(this, QStringLiteral("Error"), QStringLiteral("Failed to save drawing file."));
//         }
//     }
// }

void MainWindow::saveDrawing()
{
    qDebug() << "=== DEBUG: Save Drawing ===";
    
    if (m_currentFile.isEmpty()) {
        qDebug() << "No current file, calling saveDrawingAs...";
        saveDrawingAs();
    } else {
        qDebug() << "Saving to:" << m_currentFile;
        if (m_drawingWidget) {
            bool success = m_drawingWidget->saveToFile(m_currentFile);
            qDebug() << "saveToFile returned:" << success;
            
            if (success) {
                emit m_drawingWidget->modified(false);
                m_statusBar->showMessage(QString(QStringLiteral("Saved: %1")).arg(m_currentFile), 3000);
            } else {
                QMessageBox::critical(this, QStringLiteral("Error"), 
                    QStringLiteral("Failed to save drawing file."));
            }
        } else {
            qDebug() << "ERROR: m_drawingWidget is null!";
        }
    }
    qDebug() << "=== END DEBUG ===";
}

void MainWindow::saveDrawingAs()
{
    QString fileName = QFileDialog::getSaveFileName(this, QStringLiteral("Save Drawing"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        QStringLiteral("Drawing Files (*.drw);;All Files (*)"));
    
    if (!fileName.isEmpty()) {
        m_currentFile = fileName;
        saveDrawing();
    }
}

void MainWindow::printDrawing()
{
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog printDialog(&printer, this);
    
    if (printDialog.exec() == QDialog::Accepted) {
        QPainter painter(&printer);
        m_drawingWidget->render(&painter);
    }
}

void MainWindow::exportToImage()
{
    QString fileName = QFileDialog::getSaveFileName(this, QStringLiteral("Export to Image"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        QStringLiteral("PNG Files (*.png);;JPEG Files (*.jpg *.jpeg);;BMP Files (*.bmp);;All Files (*)"));
    
    if (!fileName.isEmpty()) {
        QPixmap pixmap(m_drawingWidget->size());
        m_drawingWidget->render(&pixmap);
        
        if (pixmap.save(fileName)) {
            m_statusBar->showMessage(QString(QStringLiteral("Exported: %1")).arg(fileName), 3000);
        } else {
            QMessageBox::critical(this, QStringLiteral("Error"), QStringLiteral("Failed to export image."));
        }
    }
}

// ==================== Edit Actions ====================

void MainWindow::undo()
{
    m_drawingWidget->undo();
}

void MainWindow::redo()
{
    m_drawingWidget->redo();
}

void MainWindow::copy()
{
    // Implementation for copying drawing to clipboard
    QPixmap pixmap(m_drawingWidget->size());
    m_drawingWidget->render(&pixmap);
    QApplication::clipboard()->setPixmap(pixmap);
    
    m_statusBar->showMessage(QStringLiteral("Drawing copied to clipboard"), 2000);
}

void MainWindow::paste()
{
    // Implementation for pasting from clipboard
    const QMimeData *mimeData = QApplication::clipboard()->mimeData();
    if (mimeData && mimeData->hasImage()) {
        QMessageBox::information(this, QStringLiteral("Paste"), QStringLiteral("Image paste functionality would go here."));
    }
}

void MainWindow::clearAll()
{
    QMessageBox::StandardButton reply = QMessageBox::question(this, QStringLiteral("Clear All"),
        QStringLiteral("Are you sure you want to clear the entire drawing?"),
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        m_drawingWidget->clear();
    }
}

// ==================== View Actions ====================

void MainWindow::toggleToolbar()
{
    m_mainToolbar->setVisible(!m_mainToolbar->isVisible());
}

void MainWindow::toggleStatusbar()
{
    m_statusBar->setVisible(!m_statusBar->isVisible());
}

void MainWindow::toggleFullscreen()
{
    if (m_fullscreen) {
        showNormal();
        m_fullscreen = false;
    } else {
        showFullScreen();
        m_fullscreen = true;
    }
}

void MainWindow::zoomIn()
{
    m_zoomFactor *= 1.2;
    m_drawingWidget->setZoom(m_zoomFactor);
}

void MainWindow::zoomOut()
{
    m_zoomFactor /= 1.2;
    m_drawingWidget->setZoom(m_zoomFactor);
}

void MainWindow::resetZoom()
{
    m_zoomFactor = 1.0;
    m_drawingWidget->setZoom(m_zoomFactor);
}

// ==================== Settings Actions ====================

void MainWindow::showPreferences()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Preferences"));
    
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    
    QCheckBox *autoSaveCheck = new QCheckBox(QStringLiteral("Auto-save every 5 minutes"));
    autoSaveCheck->setChecked(m_settings.value(QStringLiteral("autoSave"), false).toBool());
    
    QSpinBox *undoStepsSpin = new QSpinBox();
    undoStepsSpin->setRange(10, 1000);
    undoStepsSpin->setValue(m_settings.value(QStringLiteral("undoSteps"), 100).toInt());
    undoStepsSpin->setPrefix(QStringLiteral("Undo steps: "));
    
    QButtonGroup *themeGroup = new QButtonGroup(&dialog);
    QRadioButton *lightTheme = new QRadioButton(QStringLiteral("Light Theme"));
    QRadioButton *darkTheme = new QRadioButton(QStringLiteral("Dark Theme"));
    themeGroup->addButton(lightTheme);
    themeGroup->addButton(darkTheme);
    darkTheme->setChecked(m_darkMode);
    lightTheme->setChecked(!m_darkMode);
    
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    
    layout->addWidget(new QLabel(QStringLiteral("General Settings:")));
    layout->addWidget(autoSaveCheck);
    layout->addWidget(undoStepsSpin);
    layout->addWidget(new QLabel(QStringLiteral("Theme:")));
    layout->addWidget(lightTheme);
    layout->addWidget(darkTheme);
    layout->addWidget(buttons);
    
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    
    if (dialog.exec() == QDialog::Accepted) {
        m_settings.setValue(QStringLiteral("autoSave"), autoSaveCheck->isChecked());
        m_settings.setValue(QStringLiteral("undoSteps"), undoStepsSpin->value());
        
        bool newDarkMode = darkTheme->isChecked();
        if (newDarkMode != m_darkMode) {
            m_darkMode = newDarkMode;
            applyStyle();
        }
    }
}

void MainWindow::toggleDarkMode()
{
    m_darkMode = !m_darkMode;
    applyStyle();
}

void MainWindow::toggleAntialiasing()
{
    m_drawingWidget->setAntialiasingEnabled(!m_drawingWidget->isAntialiasingEnabled());
}

// ==================== Help Actions ====================

void MainWindow::showAbout()
{
    QString aboutText = QStringLiteral(
        "<h2>Widget Practice Pro</h2>"
        "<p>Version 2.0.0</p>"
        "<p>A comprehensive Qt widget demonstration application.</p>"
        "<p>Features:</p>"
        "<ul>"
        "<li>Optimized drawing with performance controls</li>"
        "<li>Platform-agnostic widget examples</li>"
        "<li>Interactive widget demonstrations</li>"
        "<li>Country information dialog</li>"
        "<li>Professional UI with themes</li>"
        "</ul>"
        "<p>Built with Qt %1</p>"
        "<p>&copy; 2024 Widget Practice Pro. All rights reserved.</p>"
    ).arg(QT_VERSION_STR);
    
    QMessageBox::about(this, QStringLiteral("About Widget Practice Pro"), aboutText);
}

void MainWindow::showHelp()
{
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://qt.io/learn")));
}

void MainWindow::showShortcuts()
{
    QString shortcuts = QStringLiteral(
        "<h3>Keyboard Shortcuts</h3>"
        "<table>"
        "<tr><td><b>Ctrl+N</b></td><td>New drawing</td></tr>"
        "<tr><td><b>Ctrl+O</b></td><td>Open drawing</td></tr>"
        "<tr><td><b>Ctrl+S</b></td><td>Save drawing</td></tr>"
        "<tr><td><b>Ctrl+Shift+S</b></td><td>Save drawing as</td></tr>"
        "<tr><td><b>Ctrl+P</b></td><td>Print drawing</td></tr>"
        "<tr><td><b>Ctrl+Z</b></td><td>Undo</td></tr>"
        "<tr><td><b>Ctrl+Y</b></td><td>Redo</td></tr>"
        "<tr><td><b>Ctrl+C</b></td><td>Copy drawing</td></tr>"
        "<tr><td><b>Ctrl+V</b></td><td>Paste</td></tr>"
        "<tr><td><b>Ctrl++</b></td><td>Zoom in</td></tr>"
        "<tr><td><b>Ctrl+-</b></td><td>Zoom out</td></tr>"
        "<tr><td><b>Ctrl+0</b></td><td>Reset zoom</td></tr>"
        "<tr><td><b>F11</b></td><td>Toggle fullscreen</td></tr>"
        "<tr><td><b>F1</b></td><td>Help</td></tr>"
        "</table>"
    );

    QMessageBox::information(this, QStringLiteral("Keyboard Shortcuts"), shortcuts);
}

// ==================== Tool Actions ====================

void MainWindow::setToolPen()
{
    m_drawingWidget->setTool(OptimizedDrawingWidget::Pen);
    m_statusBar->showMessage(QStringLiteral("Selected: Pen tool"), 1000);
}

void MainWindow::setToolLine()
{
    m_drawingWidget->setTool(OptimizedDrawingWidget::Line);
    m_statusBar->showMessage(QStringLiteral("Selected: Line tool"), 1000);
}

void MainWindow::setToolRectangle()
{
    m_drawingWidget->setTool(OptimizedDrawingWidget::Rectangle);
    m_statusBar->showMessage(QStringLiteral("Selected: Rectangle tool"), 1000);
}

void MainWindow::setToolEllipse()
{
    m_drawingWidget->setTool(OptimizedDrawingWidget::Ellipse);
    m_statusBar->showMessage(QStringLiteral("Selected: Ellipse tool"), 1000);
}

void MainWindow::setToolEraser()
{
    m_drawingWidget->setTool(OptimizedDrawingWidget::Eraser);
    m_statusBar->showMessage(QStringLiteral("Selected: Eraser tool"), 1000);
}

// ==================== Stats Updates ====================

void MainWindow::updateDrawingStats(const QString &stats)
{
    m_statsLabel->setText(stats);
}

void MainWindow::updatePerformanceStats(qint64 paintTime, int paintEvents)
{
    m_perfLabel->setText(QString(QStringLiteral("Paint: %1µs | Events: %2")).arg(paintTime).arg(paintEvents));
}

// ==================== Event Handlers ====================

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_drawingWidget->isModified()) {
        QMessageBox::StandardButton reply = QMessageBox::question(this, QStringLiteral("Save Changes"),
            QStringLiteral("The drawing has been modified. Save changes before closing?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        
        if (reply == QMessageBox::Save) {
            saveDrawing();
            event->accept();
        } else if (reply == QMessageBox::Discard) {
            event->accept();
        } else {
            event->ignore();
        }
    } else {
        event->accept();
    }
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    
    // Center window on first show
    if (!m_settings.contains(QStringLiteral("geometry"))) {
        QScreen *screen = QGuiApplication::primaryScreen();
        QRect screenGeometry = screen->availableGeometry();
        QSize windowSize = size();
        
        move((screenGeometry.width() - windowSize.width()) / 2,
             (screenGeometry.height() - windowSize.height()) / 2);
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    // Handle escape key to exit fullscreen
    if (event->key() == Qt::Key_Escape && m_fullscreen) {
        toggleFullscreen();
        event->accept();
        return;
    }
    
    // Handle F5 to refresh
    if (event->key() == Qt::Key_F5) {
        m_drawingWidget->update();
        event->accept();
        return;
    }
    
    QMainWindow::keyPressEvent(event);
}