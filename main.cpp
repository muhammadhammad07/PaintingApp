#include "MainWindow.h"

#include <QApplication>
#include <QStyleFactory>
#include <QFile>
#include <QStyle>
#include <QFontDatabase>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // Set application metadata
    app.setApplicationName(QStringLiteral("Widget Practice Pro"));
    app.setApplicationVersion(QStringLiteral("2.0.0"));
    app.setOrganizationName(QStringLiteral("Widget Practice"));
    app.setOrganizationDomain(QStringLiteral("widgetpractice.com"));
    
    // Enable high DPI scaling
    app.setAttribute(Qt::AA_EnableHighDpiScaling);
    app.setAttribute(Qt::AA_UseHighDpiPixmaps);
    
    // Set default style to Fusion (cross-platform)
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    
    // Load fonts if available
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Roboto-Regular.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Roboto-Bold.ttf"));
    
    // Set default font
    QFont defaultFont(QStringLiteral("Segoe UI"), 10);
    app.setFont(defaultFont);
    
    // Load and apply style sheet
    QFile styleFile(QStringLiteral(":/styles/dark_style.qss"));
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString styleSheet = QLatin1String(styleFile.readAll());
        app.setStyleSheet(styleSheet);
        styleFile.close();
    } else {
        qDebug() << QStringLiteral("Could not load stylesheet, using default Fusion style.");
    }
    
    // Create and show main window
    MainWindow window;
    window.show();
    
    // Handle command line arguments
    if (app.arguments().size() > 1) {
        QString filePath = app.arguments().at(1);
        // You could implement file loading here
        qDebug() << QStringLiteral("File argument provided:") << filePath;
    }
    
    return app.exec();
}