#include <QApplication>
#include "screensaver.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    ScreenSaver screensaver;
    screensaver.setWindowTitle("Guitar Hero - Screen Saver");
    
    // На macOS - устанавливаем полноэкранный режим без строки меню
    screensaver.showFullScreen();
    
    return app.exec();
}