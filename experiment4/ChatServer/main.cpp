#include "mainwindow.h"

#include <QApplication>
#include <QPalette>
#include <QStyleHints>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setStyle("Fusion");
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    a.styleHints()->setColorScheme(Qt::ColorScheme::Light);
#endif
    QPalette lightPalette;
    lightPalette.setColor(QPalette::Window, QColor("#f4f6f9"));
    lightPalette.setColor(QPalette::WindowText, QColor("#1f2328"));
    lightPalette.setColor(QPalette::Base, QColor("#ffffff"));
    lightPalette.setColor(QPalette::AlternateBase, QColor("#f6f8fa"));
    lightPalette.setColor(QPalette::Text, QColor("#1f2328"));
    lightPalette.setColor(QPalette::PlaceholderText, QColor("#8c959f"));
    lightPalette.setColor(QPalette::Button, QColor("#ffffff"));
    lightPalette.setColor(QPalette::ButtonText, QColor("#1f2328"));
    lightPalette.setColor(QPalette::Highlight, QColor("#009688"));
    lightPalette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    a.setPalette(lightPalette);

    MainWindow w;
    w.show();
    return a.exec();
}
