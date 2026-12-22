# Victus Kontrol, Adım 1: arayüz ve canlı ölçümler

> Görevler sırayla uygulanır, adımlar `- [ ]` ile izlenir.

**Goal:** Donanıma hiç yazmadan canlı ölçüm gösteren ve davranış seçeneklerini kaydeden, çalışan bir KDE uygulaması.

**Architecture:** `victuscore` statik kütüphanesi ölçüm, bellek ve ayar mantığını taşır; dosya kökünü parametre alır, sahte ağaçta test edilir. `victus-kontrol` uygulaması bunu `Backend` nesnesiyle QML'e açar. 2. adımdaki servis aynı kütüphaneyi kullanacak.

**Tech Stack:** C++20, Qt 6.12, Kirigami 6.33, kirigami-addons FormCard, CMake, QtTest.

**Spec:** `docs/2026-12-22-victus-kontrol-tasarim.md`

## Global Constraints

- Sysfs, procfs veya cgroup dosyalarına yazma yok. Root gerekmez.
- Uyuyan NVIDIA kartı ölçüm için uyandırılmaz (`power/runtime_status` = `suspended` ise `nvidia-smi` çalışmaz).
- Henüz donanıma bağlı olmayan her kontrolün sayfasında bunu söyleyen bir `Kirigami.InlineMessage` bulunur.
- Arayüz metinleri Türkçe. Renkler yalnızca `Kirigami.Theme`'den.
- Okunamayan değer `–` görünür, asla `0` görünmez.
- Ek paket kurulmaz: `extra-cmake-modules` olmadan derlenir.

## Review Focus

1. hwmon numaraları her açılışta değişir: sensör adla bulunur. (Görev 1)
2. NVIDIA uykuda ya da yeni uyanmış: komut çalışmaz, 150 W üstü ve 0-120 °C dışı değer atılır. (Görev 1)
3. Pil, fan veya sensör yok: değer boş kalır, uygulama çökmez. (Görev 1)
4. Uygulama tarama sırasında kapanır veya cgroup adında `\x2d` vardır: atlanır, ad düzgün çözülür. (Görev 2)
5. Ayar dosyası bozuk ya da sınır dışı: başlangıç değerine veya en yakın geçerli değere dönülür. (Görev 3)

---

### Görev 1: Ölçümler

**Files:** Create `CMakeLists.txt`, `src/core/telemetry.{h,cpp}`; Test `tests/test_telemetry.cpp`

**Interfaces (Produces):**
```cpp
struct Snapshot {
  std::optional<double> cpuTemp, cpuWatts, gpuTemp, gpuWatts, nvmeTemp, batteryHealth;
  std::optional<int> fan1Rpm, fan2Rpm, batteryPercent, gpuMhz, gpuUtil, muxMode;
  std::optional<qint64> gpuMemUsedMb, gpuMemTotalMb;
  QString batteryStatus, powerProfile, boardName;
  bool gpuAsleep = false;
};
struct GpuReading { std::optional<double> temp, watts; std::optional<int> util, mhz; std::optional<qint64> memUsed, memTotal; };
class Telemetry { public: explicit Telemetry(QString root = "/"); Snapshot read(); bool gpuAsleep() const; };
GpuReading parseNvidiaSmi(const QByteArray &csv);
std::optional<double> wattsFromEnergy(quint64 prevUj, quint64 nowUj, quint64 maxUj, double seconds);
```

- [ ] Testleri yaz: `findsSensorsByNameNotNumber`, `missingSensorsAreEmpty`, `batteryHealth` (52940000/70070000 → %75,6), `suspendedGpuIsReported`, `parsesSmi` (`"44, 20.10, 6, 315, 38, 6141"`), `rejectsBogusSmi` (`590.01` W → boş), `energyWrapsAround`
- [ ] Çalıştır: `cmake -B build && cmake --build build` → derleme hatası beklenir
- [ ] Uygula. İşlemci sıcaklığı `coretemp` içinde etiketi `Package id 0` olan girdidir
- [ ] `ctest --test-dir build` → geçer

### Görev 2: Bellek

**Files:** Create `src/core/memory.{h,cpp}`; Test `tests/test_memory.cpp`

**Interfaces (Produces):**
```cpp
struct MemInfo { qint64 totalMb, availableMb, swapUsedMb; };
struct AppMemory { QString id, name; qint64 ramMb, swapMb; };
std::optional<MemInfo> readMemInfo(const QString &root);
QString appNameFromUnit(const QString &unit);
QList<AppMemory> readApps(const QString &root, uint uid); // ram+swap'a göre azalan
```

- [ ] Testleri yaz: `parsesMemInfo`, `unitNames` (`app-antigravity\x2dide@5d33.service` → `antigravity-ide`; `app-org.kde.dolphin-2814.scope` → `org.kde.dolphin`), `mergesSameApp`, `skipsVanishedUnits`, `sortsByTotal`
- [ ] Başarısız olduğunu gör, uygula, `ctest` → geçer

### Görev 3: Ayarlar

**Files:** Create `src/core/settings.{h,cpp}`; Test `tests/test_settings.cpp`

**Interfaces (Produces):** `struct CurvePoint { int temp; int percent; };` ve tasarımdaki tabloyu taşıyan `Settings` (`chargeLimitEnabled`, `chargeStop`, `chargeStart`, `chargeFallback`, `fanFailsafe`, `cpuMaxTemp`, `gpuMaxTemp`, `memoryPressureAction`, `showDropCaches`, `updateMode`, `mode`, `fanCurve1`, `fanCurve2`); `Settings sanitized(Settings)`, `Settings loadSettings(path)`, `bool saveSettings(path, Settings)` (JSON, `QSaveFile`).

- [ ] Testleri yaz: `defaultsMatchSpec` (80/75/95/87), `clampsOutOfRange` (cpu 120 → 95, gpu 20 → 70), `startStaysBelowStop` (dur 80, başla 90 → 78), `corruptFileGivesDefaults`, `curveFloor` (70 °C ve üstü en az %40), `curveIsMonotonic`, `roundTrip`
- [ ] Başarısız olduğunu gör, uygula, `ctest` → geçer

### Görev 4: Uygulama

**Files:** Create `src/app/{main.cpp,backend.h,backend.cpp}`, `src/app/qml/{Main,OverviewPage,FansPage,KeyboardPage,BatteryPage,MemoryPage,GpuPage,DriversPage,SettingsPage,StatTile,Sparkline,CurveEditor}.qml`

**Interfaces:** Consumes Görev 1-3. Produces: `Backend` (QML singleton): 2 saniyelik ölçüm, 60 örneklik geçmiş, ayar özellikleri. `nvidia-smi` `QProcess` ile eşzamansız çalışır. Pencere gizliyken ölçüm durur.

- [ ] Sayfaları tasarımdaki yerleşimle yap. Çizgi grafik: tek seri, 2 px, üzerine gelince değer
- [ ] `QT_QPA_PLATFORM=offscreen` ile her sayfayı aç: QML uyarısı olmamalı
- [ ] Her sayfanın ekran görüntüsünü al, taşma ve çakışma için gözle bak
- [ ] Kullanıcıya göster: görünüm onayı
