#include "ui/SeekSlider.h"
#include <QtTest>

class SeekSliderTests : public QObject {
    Q_OBJECT
private slots:
    void clickJumpsAndReleases() {
        SeekSlider slider(nullptr);
        slider.resize(400,32);
        slider.setRange(0,100);
        slider.setTracking(false);
        slider.show();
        QCoreApplication::processEvents();
        QSignalSpy released(&slider,&QSlider::sliderReleased);
        QTest::mouseClick(&slider,Qt::LeftButton,Qt::NoModifier,QPoint(320,16));
        QCOMPARE(released.size(),1);
        QVERIFY(slider.value()>70 && slider.value()<90);
        QVERIFY(!slider.isSliderDown());
    }
};
QTEST_MAIN(SeekSliderTests)
#include "SeekSliderTests.moc"
