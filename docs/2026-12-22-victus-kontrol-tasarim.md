# Victus Kontrol: tasarım

Durum: onaylandı (davranışlar uygulamadan seçilebilir olacak şekilde). Tarih: 2026-12-22.

## Amaç

HP Victus 16-r0xxx (kart 8BBE) için, CachyOS + KDE üzerinde çalışan tek bir kontrol uygulaması. Çözmesi gereken dört dert:

1. Klavye ışığı Linux'ta kullanılamıyor.
2. 16 GB RAM yetmiyor.
3. Fan hızı kontrol edilemiyor.
4. Pil şarj sınırı yok (pil sağlığı şimdiden yaklaşık %76).

Bunların yanında ekran kartı, işlemci gücü, ekran yenileme hızı ve sürücü durumu da aynı yerde olacak.

### Kapsam dışı

- Başka laptop modelleri. Kart 8BBE değilse servis donanıma yazmaz, sadece okur.
- Voltaj düşürme, hız aşırtma, BIOS yazma.

### Olursa başarısız sayılacağımız şeyler

- Fanların düşük hızda takılı kalması.
- Uygulamanın kendisinin çok RAM yemesi. Hedef: servis 25 MB altı, pencere kapalıyken başka süreç yok (tepsi simgesi açıksa 60 MB altı).
- Donanımın desteklemediği bir ayarın çalışıyormuş gibi görünmesi.

## Donanımda bulunanlar

| Konu | Arayüz | Durum |
|---|---|---|
| Fan devri | `hp` hwmon: `fan1_input`, `fan2_input` | Okundu |
| Fan kontrolü | `pwm1`, `pwm2`, `pwm1_enable` (2 = otomatik) | Var, yazma denenmedi |
| Güç profili | power-profiles-daemon: 3 profil | Çalışıyor |
| İşlemci gücü | `intel-rapl:0`: 44 W / 55 W | Okundu, yazma denenmedi |
| Ekran kartı modu | `hp-wmi/gpu_mux_mode`, şu an 0 | Okundu, değerlerin anlamı doğrulanacak |
| GPU watt sınırı | `nvidia-smi` `[N/A]` döndürüyor | Ayar olarak sunulmayacak |
| Klavye ışığı | Çekirdekte yok. `hp-omen-extra` modülü sağlıyor | Modül yüklendi, ışık ve renk komutlarını kabul ediyor |
| Pil sınırı | Çekirdekte yok. HP WMI komutu `0x2B` ile yapılabiliyor | BIOS F.31 komutu kabul ediyor, şarjın durduğu henüz ölçülmedi |
| RAM | 2 modül, toplam 16 GB, 15,3 GB zram | Okundu |

## Yaklaşımlar

1. **Hazır Omen Space'i kurup yanına RAM aracı yazmak.** En az iş. İki ayrı uygulama olur, tasarım bize ait olmaz, sistemdeki `hp-wmi` sürücüsünü değiştirir.
2. **Kendi uygulamamız (seçilen).** Tek ekran, KDE'ye uygun, dört derde göre tasarlanmış. İş ve bakım bize ait.
3. **Omen Space servisinin üstüne kendi arayüzümüz.** Elendi: onların servis arayüzü değiştikçe bizimki bozulur.

2 numara seçildi, çünkü istenen şey kişiye özel tek bir uygulama.

## Yapı

```
 Victus Kontrol (pencere + tepsi, normal kullanıcı)
        │  system D-Bus, izinler polkit ile
 victusd (küçük servis, root)
        │
 hp-wmi (sistemin kendi sürücüsü, değişmiyor)
 victus-extra (DKMS): klavye modülü + pil modülü
```

- **Dil:** C++20 ve Qt 6. Arayüz Kirigami/QML. Gerekçe: KDE'nin kendi araçları, az RAM, servis ve arayüz için tek dil.
- **victusd:** Donanıma yazan tek parça. Yalnızca adı belli işlemleri kabul eder (ör. "fan eğrisini ayarla"), dosya yolu ya da komut kabul etmez. Aktif oturumdaki kullanıcı günlük ayarları parolasız yapar. Ekran kartı modu değişikliği parola ister.
- **Klavye modülü:** `hp-omen-extra` (GPL-2.0-or-later), kaynağı ve lisansı belirtilerek projeye alınır.
- **Pil modülü:** Yeni ve küçük bir modül. Yalnızca `0x2B` okuma ile üç güvenli yazmayı içerir: `auto`, `inhibit`, `hold`. Zorla boşaltma ve sevkiyat modları kodda bulunmaz.
- **Kurulum:** Yerel bir `PKGBUILD`. `pacman -R` ile her şey geri alınır. Ek paketler: `dkms`, `extra-cmake-modules`, `pacman-contrib`.

## Ekranlar

```
┌──────────────┬──────────────────────────────────────────────┐
│ Genel        │  [ Sessiz ]  [ Dengeli ]  [ Performans ]     │
│ Fanlar       │                                              │
│ Klavye       │  CPU  52°   18 W      GPU  44°   3 W         │
│ Pil          │  ▁▂▃▂▅▃▂              ▁▁▂▁▁▁▁                │
│ Bellek       │                                              │
│ Ekran kartı  │  Fan 1  2200 dev/dk   Fan 2  2500 dev/dk     │
│ Sürücüler    │                                              │
│ Ayarlar      │                                              │
│              │  Bellek 11 / 16 GB    Pil %80, sınırda       │
│              │  En çok: Antigravity  Klavye ışığı [ açık ]  │
└──────────────┴──────────────────────────────────────────────┘
```

- **Genel:** Mod seçimi ve dört derdin özeti. Diğer sayfalara gitmeden günlük işler buradan yapılır.
- **Fanlar:** Otomatik, sabit devir, özel eğri veya tam hız. Her fan için ayrı, sürüklenebilir sıcaklık/hız eğrisi. Canlı devir.
- **Klavye:** Açma/kapama, parlaklık, renk. Son ayar açılışta geri gelir. Klavye tek renkliyse renk seçici gizlenir.
- **Pil:** Şarj sınırı (varsayılan: %80'de dur, %75'te yeniden başla), "bu seferlik %100", pil sağlığı.
- **Bellek:** Uygulama bazında kullanım (alt süreçler birleştirilir), kapatma, uygulamaya üst sınır koyma, bellek sıkışınca bildirim. Sınır systemd `MemoryHigh` ile konur: uygulama yavaşlar, öldürülmez.
- **Ekran kartı:** Durum, sıcaklık, saat hızı sınırı, MUX modu (yeniden başlatma uyarısıyla), 60/144 Hz, "pilde 60 Hz'e geç". Uyuyan NVIDIA kartı yalnızca ölçüm için uyandırılmaz.
- **Sürücüler:** NVIDIA, çekirdek, Mesa, BIOS ve kendi modüllerimizin sürümü ve durumu. Güncelleme varsa gösterir; düğme terminalde güncellemeyi açar. Güncelleme biçimi Ayarlar'dan seçilir.
- **Ayarlar:** Aşağıdaki davranış seçenekleri.

Görünüm (kullanıcı isteğiyle değişti): KDE teması yerine kendi koyu, lacivert tasarımı. Vurgu rengi etkin güç moduna göre değişir: Sessiz yeşil, Dengeli mavi, Performans turuncu. Fanlar devir göstergesiyle gösterilir. Kirigami yerine düz Qt Quick kullanılır. Dil Türkçe.

Omen Gaming Hub'dan alınanlar: sabit devir seçimi (2000-5800, 100'er adım), eğride devir/yüzde seçeneği, işlemci ve ekran kartı kullanımı. Sonraki adımlara eklenenler: klavye efektleri (3), oyun açılınca otomatik mod (5). Alınmayanlar: ağ hızlandırıcı, hız aşırtma, voltaj düşürme, oyun mağazası.

### Davranış seçenekleri

Kullanıcının kararı: bu davranışlar sabit olmayacak, uygulamadan seçilecek. Her seçeneğin altında ne yaptığı bir cümleyle yazar.

| Ayar | Seçenekler | Başlangıç |
|---|---|---|
| Şarjı durdur | Kapalı, %60 ile %100 arası | %80 |
| Yeniden şarja başla | Durma sınırının 2 ile 20 puan altı | %75 |
| BIOS sınırı desteklemezse | "Fişi çek" bildirimi / hiçbir şey yapma | Bildirim |
| Servis çökerse fanlar | Otomatik / tam hız | Otomatik |
| İşlemci tam hız eşiği | 80 ile 95 °C arası | 95 °C |
| Ekran kartı tam hız eşiği | 70 ile 87 °C arası | 87 °C |
| Bellek sıkışınca | Bildir / seçtiğim uygulamaları sınırla / hiçbir şey yapma | Bildir |
| "RAM temizle" düğmesi | Göster / gizle | Gizle |
| Güncelleme biçimi | Tam sistem (önerilen) / yalnızca seçilen paketler (uyarıyla) | Tam sistem |

Fan koruması tümüyle kapatılamaz, yalnızca eşiği ve davranışı seçilir. Üst sınırlar (95 °C ve 87 °C) donanımı korumak içindir.

### Modlar

| Mod | Güç profili | Fan | İşlemci (sürekli / kısa süre) |
|---|---|---|---|
| Sessiz | low-power | Yumuşak eğri | 20 W / 35 W |
| Dengeli | balanced | Otomatik | 35 W / 50 W |
| Performans | performance | Dik eğri | 44 W / 55 W |

Değerler başlangıç önerisidir, uygulamadan değiştirilebilir. İşlemci gücü 55 W'ın üstüne çıkarılamaz. KDE'nin kendi güç menüsünden profil değişirse uygulama da ona uyar.

## Güvenlik kuralları

1. Servis durursa, çökerse veya donarsa fanlar seçilen güvenli duruma geçer: otomatik ya da tam hız (systemd `ExecStopPost` ve watchdog).
2. Sıcaklık okunamazsa fanlar otomatiğe döner.
3. İşlemci veya GPU seçilen eşiğe ulaşırsa (en fazla 95 °C ve 87 °C) eğri yok sayılır, fanlar tam hıza çıkar. Sıcaklık 10 °C düşünce eğriye dönülür.
4. Eğride 70 °C üstü için %40'ın altı seçilemez.
5. Uykuya geçmeden önce fanlar otomatiğe alınır, uyanınca ayar yeniden uygulanır.
6. Her yazmadan sonra değer geri okunur. Uyuşmuyorsa ekranda hata görünür.
7. BIOS pil komutunu reddederse sınır çalışıyormuş gibi gösterilmez. Seçime göre "fişi çek" bildirimi gelir.

## Test

- Servis, sysfs kökünü parametre olarak alır. Testler sahte bir klasör ağacında çalışır: eğri hesabı, histerezis, güvenlik kuralları, pil sınırı.
- Gerçek donanıma ilk yazmalar tek tek ve kullanıcının onayıyla yapılır. Sıra: fan, klavye, pil, işlemci gücü, MUX.

## Yapım sırası

Her adımın sonunda çalışan bir şey olur.

1. **Arayüz ve canlı ölçümler.** Donanıma yazmaz. Görünüm burada beğenilir ya da değiştirilir.
2. **Fan kontrolü** ve güvenlik kuralları.
3. **Klavye ışığı ve pil sınırı** (DKMS modülleri).
4. **Bellek sayfası.**
5. **Modlar, işlemci gücü, ekran kartı, yenileme hızı.**
6. **Sürücüler sayfası, tepsi simgesi, paketleme.**

## Riskler

- **Pil komutu bu BIOS'ta çalışmayabilir.** 3. adımın başında tek bir okumayla anlaşılır.
- **Çekirdek güncellemesi ek modülleri bozabilir.** Etkisi klavye ışığı ve pil sınırıyla kalır; fanlar sistemin kendi sürücüsüyle çalışmaya devam eder.
- **RAM yetersizliği yazılımla tam çözülmez.** Kalıcı çözüm 2×16 GB'a geçmektir.

## Yapana bırakılanlar

Eğri çiziminin ayrıntıları, simgeler, D-Bus metot adları, ayar dosyası biçimi, bildirim metinleri.
