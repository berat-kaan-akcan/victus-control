# Victus Kontrol

HP Victus dizüstüler için Linux'ta çalışan kontrol uygulaması: fan devri, güç modu, sıcaklıklar, bellek ve pil tek pencerede.

![Genel sayfası](docs/gorseller/genel.png)

## Durum

Geliştirme aşamasında (0.3.0).

> **Dikkat:** Fan kontrolü şimdiye kadar yalnızca taklit donanımda sınandı, gerçek bir bilgisayarda henüz denenmedi. Desteklenen tek model Victus 16-r0xxx (anakart `8BBE`). Diğer modellerde yalnızca ölçümler gösterilir.

| Özellik | Durum |
| --- | --- |
| Sıcaklık, fan devri, bellek, pil ve ekran kartı ölçümleri | Çalışıyor |
| Sessiz, Dengeli, Performans modları | Çalışıyor |
| Şarjda ve pilde ayrı mod, pilde 60 Hz ekran (KDE Plasma) | Hazır, fiş çekilerek henüz denenmedi |
| Fan: otomatik, sabit devir, sıcaklık eğrisi, tam hız | Hazır, gerçek donanımda henüz denenmedi |
| Klavye ışığı | Yapılacak |
| Pil şarj sınırı | Yapılacak |
| Bellek sıkışınca uygulama sınırlama | Yapılacak |
| Sürücü ve güncelleme denetimi | Yapılacak |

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

Paket, `victusd` fan servisini de başlatır. Uygulamada otomatik dışında bir fan modu seçilene kadar fanları bilgisayarın kendisi yönetir. Tek istisna, sıcaklık sınırı aşılınca fanların tam hıza çıkmasıdır.

![Fanlar sayfası](docs/gorseller/fanlar.png)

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

Tasarım notları [docs](docs) klasöründe.

Saira yazı tipi SIL Open Font License ile dağıtılır ([OFL.txt](src/app/fonts/OFL.txt)).
