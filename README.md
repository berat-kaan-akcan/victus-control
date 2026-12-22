# Victus Kontrol

HP Victus dizüstüler için Linux'ta çalışan kontrol uygulaması: fan devri, şarj sınırı, klavye ışığı, güç modu, sıcaklıklar ve bellek tek pencerede.

![Genel sayfası](docs/gorseller/genel.png)

## Durum

Geliştirme aşamasında (0.6.0).

> **Dikkat:** Şimdiye kadar tek bir bilgisayarda denendi (BIOS F.31). Desteklenen tek model Victus 16-r0xxx (anakart `8BBE`). Diğer modellerde yalnızca ölçümler gösterilir.

| Özellik | Durum |
| --- | --- |
| Sıcaklık, fan devri, bellek, pil ve ekran kartı ölçümleri | Çalışıyor |
| Sessiz, Dengeli, Performans modları | Çalışıyor |
| Şarjda ve pilde ayrı mod, pilde 60 Hz ekran (KDE Plasma) | Çalışıyor |
| Fan: otomatik, sabit devir, sıcaklık eğrisi, tam hız | Çalışıyor, ölçülen devir seçilenden yaklaşık 100 sapabilir |
| Klavye ışığı: açma, parlaklık, renk | Çalışıyor |
| Pil şarj sınırı | Çalışıyor |
| Uygulama başına RAM sınırı, bellek sıkışınca bildirim veya sıkıştırma | Çalışıyor |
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

![Klavye sayfası](docs/gorseller/klavye.png)

## Pil sınırı

BIOS yüzde olarak bir sınır tanımaz, yalnızca şarjı durdurup başlatabilir. Sınırı bu yüzden servis tutar: bilgisayar kapalıyken çalışmaz, servis durunca pil yeniden normal şarj olur.

## RAM sınırı

Bellek sayfasında bir uygulamaya sınır koyunca `~/.config/systemd/user` altına küçük bir ayar dosyası yazılır (`MemoryHigh`). Uygulama kapanmaz, sınırı aşan belleği sıkıştırılır. Sınır pencere kapalıyken ve uygulama yeniden açıldığında da geçerlidir. Uygulamanın birden çok penceresi ayrı süreç grubundaysa sınır her birine ayrı uygulanır.

`victus-memory`, RAM sıkışınca haber veren küçük bir kullanıcı servisidir. Ayarlardan "Hiçbir şey" seçilirse çalışmaz.

## Güncellemeler

Sürücüler sayfası `checkupdates`, `paru` veya `yay` ve `fwupdmgr` ile bekleyen güncellemeleri gösterir. Uygulama kendisi paket kurmaz: düğme bir terminal açar, parola orada girilir. Varsa `arch-update` (`cachy-update` paketi), yoksa `sudo pacman -Syu` çalışır. Ayarlardan paketleri tek tek atlama seçeneği açılabilir, ama Arch tabanlı sistemlerde bu önerilmez.

![Sürücüler sayfası](docs/gorseller/suruculer.png)

## Fan güvenliği

- İşlemci 95 °C'ye veya ekran kartı 87 °C'ye ulaşırsa fanlar her modda tam hıza çıkar. Sınırlar ayarlardan düşürülebilir.
- Sıcaklık okunamazsa veya servis çökerse fanlar güvenli duruma geçer.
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
