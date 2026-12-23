# Victus Kontrol

HP Victus dizüstüler için Linux'ta çalışan kontrol uygulaması: fan devri, şarj sınırı, klavye ışığı, güç modu, sıcaklıklar ve bellek tek pencerede.

![Genel sayfası](docs/gorseller/genel.png)

## Durum

Geliştirme aşamasında (0.20.0).

> **Dikkat:** Şimdiye kadar tek bir bilgisayarda denendi (BIOS F.31). Desteklenen tek model Victus 16-r0xxx (anakart `8BBE`). Diğer modellerde yalnızca ölçümler gösterilir.

| Özellik | Durum |
| --- | --- |
| Sıcaklık, fan devri, bellek, pil ve ekran kartı ölçümleri | Çalışıyor |
| Sessiz, Dengeli, Performans modları | Çalışıyor |
| Şarjda ve pilde ayrı mod, pilde 60 Hz ekran (KDE Plasma) | Çalışıyor |
| Fan: otomatik, sabit devir, sıcaklık eğrisi, tam hız | Çalışıyor, ölçülen devir seçilenden yaklaşık 100 sapabilir |
| Oyun açılınca performans modu ve seçilen fan modu, kapanınca eski hali | Taklit oyunlarla denendi, gerçek oyunla henüz denenmedi |
| İşlemci güç sınırı (şarjda ve pilde ayrı), ekran kartı hız sınırı | Çalışıyor |
| NVIDIA kartını hangi programın uyandırdığı ve açık tuttuğu | Çalışıyor |
| Seçilen uygulamaların yalnızca Intel kartını kullanması | Chrome ile denendi, çalışıyor |
| SSD sağlığı, yazılan veri, çalışma süresi; RAM modüllerinin sıcaklığı | Çalışıyor |
| Uyarılar: işlemci ısınınca, pil azalınca, ekran kartı boşuna uyanık kalınca, SSD sorun bildirince | Çalışıyor |
| Saatin yanında sıcaklığı gösteren simge, güç ve fan modu menüsü | Çalışıyor |
| Hazır profiller (Ders, Oyun, Gece ve kendi eklediklerin) | Çalışıyor |
| Klavye ışığı: açma, parlaklık, renk, efektler | Çalışıyor |
| OMEN tuşu: uygulamayı açma, güç modu veya tam fan (KDE Plasma) | Çalışıyor |
| Pil şarj sınırı | Çalışıyor |
| Pilde kalan süre, tüketim, doluluk ve sağlık geçmişi | Çalışıyor |
| Uygulama başına RAM sınırı, bellek sıkışınca bildirim veya sıkıştırma | Çalışıyor |
| "RAM temizle" düğmesi (disk önbelleğini boşaltır, ayarlardan gizlenebilir) | Çalışıyor |
| Sürücü sürümleri, güncelleme denetimi, güncellemeyi terminalde başlatma | Çalışıyor |

Anakart modelini öğrenmek için:

```sh
cat /sys/class/dmi/id/board_name
```

## Kurulum (Arch, CachyOS)

```sh
git clone https://github.com/berat-kaan-akcan/victus-control.git
cd victus-control/packaging
makepkg -si
```

Bu komut iki paketi birden kurar: uygulama (`victus-kontrol`) ve sürücüler (`victus-kontrol-dkms`). Sürücüler için çekirdeğinin başlık paketi de gerekir, örneğin `linux-headers`. Klavye ışığı ve şarj sınırı, bilgisayar yeniden başlatılınca çalışmaya başlar.

Paket, `victusd` fan servisini de başlatır. Uygulamada otomatik dışında bir fan modu seçilene kadar fanları bilgisayarın kendisi yönetir. Tek istisna, sıcaklık sınırı aşılınca fanların tam hıza çıkmasıdır.

![Fanlar sayfası](docs/gorseller/fanlar.png)

## Profiller

Bir profil güç modunu, fanları, klavye ışığını ve işlemci güç sınırını tek tıkla birlikte değiştirir. Ders, Oyun ve Gece hazır gelir, içerikleri değiştirilebilir, altıya kadar profil eklenebilir. "Değiştirme" seçilen bölüm olduğu gibi kalır. Saatin yanındaki simgenin sağ tık menüsünden de geçilebilir.

![Profiller sayfası](docs/gorseller/profiller.png)

## Pil

Pil sayfası pildeyken kalan süreyi ve tüketimi, şarj olurken sınıra kadar kalan süreyi, fişteyken de son 7 günün ortalamasıyla fişten çekince ne kadar gideceğini gösterir. Hepsi tahmindir: kalan süre son birkaç dakikanın tüketiminden hesaplanır, yapılan işe göre değişir.

Doluluk geçmişi sistemin pil servisinden (UPower) gelir ve yaklaşık bir haftayı kapsar. Pil sağlığını `victusd` günde bir kez `/var/lib/victus-kontrol/battery-health` dosyasına yazar. Kalan süre, simgenin üzerine gelince de görünür.

![Pil sayfası](docs/gorseller/pil.png)

## SSD ve RAM sıcaklığı

SSD sayfası diskin kendi tuttuğu kayıtları gösterir: kalan ömür, yazılan ve okunan veri, çalışma süresi, veri hataları, yedek alan ve ani kapanmalar. Disk bir sorun bildirirse sayfanın başında ne yapılacağı yazar. Kalan ömür, üreticinin öngördüğü yazma miktarına göredir; ne zaman dolacağı şimdiye kadarki hızdan hesaplanan bir tahmindir.

Bilgiler sistemin disk servisinden (`udisks2`) gelir, root yetkisi gerekmez ve yaklaşık 10 dakikada bir yenilenir. Yalnızca NVMe diskler gösterilir.

RAM sıcaklığı Bellek ve Genel sayfalarındadır. Modüllerin kendi sensöründen (`spd5118`) okunur, iki modülden sıcak olanı gösterilir.

![SSD sayfası](docs/gorseller/ssd.png)

## Ekran kartını kim uyandırıyor?

NVIDIA kartı kullanılmayınca uyur ve güç harcamaz. Bir program kartı açınca uyanır. Ekran kartı sayfası hangi programın kartı kaç kez uyandırdığını, ne kadar uyanık tuttuğunu ve şu an kimin açık tuttuğunu gösterir.

`victusd` bunu çekirdeğin `fanotify` bildirimleriyle izler, karta dokunmaz, bu yüzden izlemek kartı uyandırmaz. Kart açılmadan uyanırsa (örneğin `lspci` donanımı tarayınca ya da kartı zaten açık tutan bir program iş verince) uyandıran "Belli değil" görünür. Kayıt bellekte tutulur, servis yeniden başlayınca sıfırlanır.

Listedeki bir uygulamada "Intel kullansın"a basınca o uygulama yalnızca Intel sürücüleriyle başlar ve NVIDIA kartını açmaz. Bunun için uygulamanın başlatma dosyası (`.desktop`) `~/.local/share/applications` altında değiştirilir, sistemin dosyalarına dokunulmaz. "Geri al" dosyayı eski haline döndürür. Seçim, uygulama menüden, panelden ya da bir bağlantıyla yeniden açılınca geçerli olur; terminalden başlatılan programları, Flatpak uygulamalarını ve CUDA kullanımını kapsamaz. Oyunlarda kullanılmamalı.

![Ekran kartı sayfası](docs/gorseller/ekran-karti.png)

## Uyarılar

Uyarılar sayfasında hangi durumda bildirim geleceği seçilir. Bildirimler pencere kapalıyken de gelir.

- **İşlemci çok ısınınca:** Yarım dakikanın ortalaması seçilen sıcaklığa (70 ile 95 °C arası) ulaşınca. Kısa tepeler sayılmaz. İşlemci 10 °C soğumadan ve 15 dakika geçmeden tekrarlanmaz.
- **Pil azalınca:** Pildeyken seçilen doluluğun altına inince bir kez. KDE'nin kendi uyarısı %10'da geldiği için en düşük seçenek %15'tir.
- **Ekran kartı boşuna uyanık kalınca:** NVIDIA kartı seçilen süre boyunca (5 ile 60 dakika arası) uyumazsa kullanımına bakılır. Üç bakışta da %5'i geçmiyorsa kartı açık tutan uygulamalarla birlikte bildirilir. Uyuyan karta dokunulmaz, karta bağlı ekran varken uyarılmaz.
- **SSD sorun bildirince:** Disk veri hatası, biten yedek alan, düşen güvenilirlik veya aşırı ısınma bildirince ya da sağlığı seçilen değere (%5 ile %50 arası) inince. Bildirim sen kapatana kadar kalır. Veri hatası yalnızca sayısı artınca, sağlık bir kez ve ömür dolunca bir kez daha, diğerleri sürdükçe günde bir kez tekrarlanır. Diske 10 dakikada bir bakılır. KDE'nin `plasma-disks` paketi de disk arızasını bildirir, kuruluysa birini kapatmak yeterlidir.
- **RAM sıkışınca:** Bildirim gelir ya da en büyük uygulamanın belleği kendiliğinden sıkıştırılır.

![Uyarılar sayfası](docs/gorseller/uyarilar.png)

## Klavye ışığı

Işık sabit yanabilir ya da üç efektten biri seçilebilir:

- **Yanıp sönme:** Seçilen renk yavaşça söner ve yeniden parlar.
- **Renk geçişi:** Renkler sırayla birbirine dönüşür.
- **Sıcaklık:** İşlemci 45 °C ve altındayken mavi, 90 °C ve üstünde kırmızı yanar, arada yeşil ve sarıdan geçer.

İlk ikisinin hızı ayarlanır. Efekt pilde durur ve ışık seçilen renkte sabit kalır, istenirse pilde de sürer. Bu modelde klavyenin tamamı tek renk yanıyor, bu yüzden bölümlere ayrı renk veya dalga efekti yok.

![Klavye sayfası](docs/gorseller/klavye.png)

## OMEN tuşu

Klavye sayfasından tuşun ne yapacağı seçilir:

- **Uygulama:** Victus Kontrol açılır, açıksa öne gelir. Kurulunca bu seçilidir.
- **Güç modu:** Her basışta Sessiz, Dengeli ve Performans arasında sıradakine geçilir.
- **Tam fan:** Fanlar tam hıza çıkar, yeniden basınca önceki fan moduna döner.
- **Kapalı:** Tuş bir şey yapmaz.

Tuşu KDE'nin genel kısayolları dinler, bunun için arka planda ayrı bir program çalışmaz. Aynı seçimler Sistem Ayarları'ndaki Kısayollar sayfasında da görünür, oradan başka tuşlar da verilebilir. Tuş Linux'ta "HP WMI hotkeys" aygıtından `KEY_PROG2`, KDE'de "Launch (2)" olarak gelir.

## Oyun modu

Bir oyun açılınca performans moduna geçilir, istenirse fanlar da sabit devre, eğriye veya tam hıza alınır. Oyun kapanınca ikisi de eski haline döner. Senin fan ve güç ayarların değiştirilmez: oyun sırasında elle başka bir mod seçersen o geçerli olur. Pildeyken yalnızca istenirse çalışır.

Tanınan oyunlar:

- Steam, Lutris, Heroic ve Prism Launcher'dan açılanlar
- Wine ile açılan Windows programları
- `game-performance` komutuyla açılanlar
- Menüde oyun kategorisinde duran uygulamalar (başlatıcıların kendisi hariç)

Tanınmayan bir uygulama Oyun modu sayfasından eklenebilir, yanlış tanınan biri listeden çıkarılabilir.

![Oyun modu sayfası](docs/gorseller/oyun.png)

## Saatin yanındaki simge

İşlemci sıcaklığını güç modunun renginde gösterir: Sessiz yeşil, Dengeli mavi, Performans turuncu. 90 °C ve üstünde sarı olur. Sağ tıklayınca güç ve fan modu değişir, tıklayınca pencere açılır. Ayrı ve küçük bir işlemdir (`victus-tray`), pencere kapalıyken de çalışır. Ayarlardan kapatılabilir.

![Simge örnekleri](docs/gorseller/simge.png)

## Güç sınırı

Bu modelde BIOS işlemciye 115 W izin veriyor, bu yüzden tam yükte 97 °C'ye çıkıyor. Güç sayfasından 15 ile 55 W arası bir sınır konabilir. Tam yükte, sınır başına yaklaşık 10 saniyelik bir denemede ölçülen:

| Sınır | Sıcaklık | Hız kaybı |
| --- | --- | --- |
| Yok | 97 °C | – |
| 45 W | 83 °C | %6 |
| 35 W | 72 °C | %14 |
| 25 W | 61 °C | %28 |

Sıcaklıklar fanlar dönerken ölçüldü. Yük başladığında fanlar duruyorsa işlemci 45 W'ta da önce 90 °C'yi biraz geçer, fanlar hızlanınca yaklaşık bir dakikada 83 °C'ye iner.

NVIDIA bu kartta watt sınırına izin vermediği için ekran kartının en yüksek hızı (MHz) sınırlanır. Servis durunca iki sınır da kalkar.

![Güç sayfası](docs/gorseller/guc.png)

## Pil sınırı

BIOS yüzde olarak bir sınır tanımaz, yalnızca şarjı durdurup başlatabilir. Sınırı bu yüzden servis tutar: bilgisayar kapalıyken çalışmaz, servis durunca pil yeniden normal şarj olur.

## RAM sınırı

Bellek sayfasında bir uygulamaya sınır koyunca `~/.config/systemd/user` altına küçük bir ayar dosyası yazılır (`MemoryHigh`). Uygulama kapanmaz, sınırı aşan belleği sıkıştırılır. Sınır pencere kapalıyken ve uygulama yeniden açıldığında da geçerlidir. Uygulamanın birden çok penceresi ayrı süreç grubundaysa sınır her birine ayrı uygulanır.

`victus-memory`, uyarıları veren ve açılan oyunları fark eden küçük bir kullanıcı servisidir. Uyarıların hepsi ve oyun modu kapatılırsa çalışmaz.

## Güncellemeler

Sürücüler sayfası `checkupdates`, `paru` veya `yay` ve `fwupdmgr` ile bekleyen güncellemeleri gösterir. Uygulama kendisi paket kurmaz: düğme bir terminal açar, parola orada girilir. Varsa `arch-update` (`cachy-update` paketi), yoksa `sudo pacman -Syu` çalışır. Ayarlardan paketleri tek tek atlama seçeneği açılabilir, ama Arch tabanlı sistemlerde bu önerilmez.

![Sürücüler sayfası](docs/gorseller/suruculer.png)

## Fan güvenliği

- İşlemci 95 °C'ye veya ekran kartı 87 °C'ye ulaşırsa fanlar her modda tam hıza çıkar. Sınırlar ayarlardan düşürülebilir.
- Sıcaklık okunamazsa veya servis çökerse fanlar güvenli duruma geçer.
- Bu modelde BIOS, kontrol kendisine geri verilince fanları 2 dakika kapalı tutar. Bilgisayar sıcaksa servis bu yüzden 60 °C'nin altına inene kadar fanları kendisi yönetir. Otomatik modda fanlar 75 °C'de hâlâ duruyorsa yine devreye girer.
- 70 °C ve üstünde devir 2400'ün altına inmez.

## Geliştirme

C++20, Qt 6 Quick, CMake.

```sh
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Arayüz görüntüleri taklit donanımla alınır:

```sh
cmake --build build --target render_pages
dbus-run-session --config-file=tests/bus.conf -- tests/render.sh build/src/daemon/victusd build/src/app/render_pages /tmp
```

Tasarım notları [docs](docs) klasöründe.

Kaynak kodu GPL-2.0-or-later ile dağıtılır ([LICENSE](driver/LICENSE)). Klavye sürücüsü [Omen Space](https://github.com/omenspace/omen-space) projesinden alındı.

Saira yazı tipi SIL Open Font License ile dağıtılır ([OFL.txt](src/app/fonts/OFL.txt)).
