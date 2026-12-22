#include "fixture.h"
#include "keyboard.h"
#include "sysfs.h"

static const QString kLeds = "sys/class/leds/";

static void addZone(FakeRoot &r, const QString &name)
{
    r.write(kLeds + name + "/brightness", "0\n");
    r.write(kLeds + name + "/multi_intensity", "0 0 255\n");
}

class TestKeyboard : public QObject {
    Q_OBJECT
private slots:
    void missingDriverIsNotAnError() {
        FakeRoot r;
        KeyboardLight k(r.path());
        QCOMPARE(k.apply(Settings()), "");
        QVERIFY(!k.present());
    }
    void paintsEveryZoneAndNothingElse() {
        FakeRoot r;
        for (const char *z : {"hp::kbd_zoned_backlight-left", "hp::kbd_zoned_backlight-wasd", "hp::lightbar-0", "input3::capslock"})
            addZone(r, z);
        KeyboardLight k(r.path());
        Settings s;
        s.keyboardColor = "#ff8001";
        s.keyboardBrightness = 40;
        QCOMPARE(k.apply(s), "");
        QVERIFY(k.present());
        for (const char *z : {"left", "wasd"}) {
            const QString dir = r.path() + "/" + kLeds + "hp::kbd_zoned_backlight-" + z;
            QCOMPARE(slurp(dir + "/multi_intensity"), "255 128 1");
            QCOMPARE(slurp(dir + "/brightness"), "102");
        }
        for (const char *z : {"hp::lightbar-0", "input3::capslock"})
            QCOMPARE(slurp(r.path() + "/" + kLeds + z + "/multi_intensity"), "0 0 255");
        s.keyboardOn = false;
        QCOMPARE(k.apply(s), "");
        QCOMPARE(slurp(r.path() + "/" + kLeds + "hp::kbd_zoned_backlight-left/brightness"), "0");
    }
    void appliesWhenDriverAppears() {
        FakeRoot r;
        KeyboardLight k(r.path());
        QCOMPARE(k.apply(Settings()), "");
        addZone(r, "hp::kbd_backlight");
        QCOMPARE(k.apply(Settings()), "");
        QCOMPARE(slurp(r.path() + "/" + kLeds + "hp::kbd_backlight/brightness"), "255");
        // Unchanged settings must not overwrite what something else set since.
        r.write(kLeds + "hp::kbd_backlight/brightness", "7");
        QCOMPARE(k.apply(Settings()), "");
        QCOMPARE(slurp(r.path() + "/" + kLeds + "hp::kbd_backlight/brightness"), "7");
    }
};
QTEST_GUILESS_MAIN(TestKeyboard)
#include "test_keyboard.moc"
