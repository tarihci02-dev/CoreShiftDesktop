# Core Shift Desktop

Windows 11 için otomatik gizlenen bir uygulama çubuğu ve ekranın üst kenarında açılan hızlı kontrol paneli. Kulaklıktan hoparlöre geç, açık bir pencereyi bul veya takvime bak. İşin bitince panel küçülür.

**[Windows x64 için indir · v1.3.0](https://github.com/tarihci02-dev/CoreShiftDesktop/raw/refs/heads/main/CoreShiftDesktop-Native-1.3.0.zip)** · [Kullanım kılavuzu](OKU.txt) · [GPL-3.0](LICENSE)

![Core Shift Desktop ayarları, aylık takvim ve uygulama çubuğu](preview.png)

## 1.3.0 sürümünde neler değişti?

- Çentiği taşımak için açık panelde saati yatay sürükle. Ayarlardan sol, orta veya sağ konumu da seçebilirsin.
- Otomatik gizleme açıkken saat de kaybolur. Paneli açmak için fareyi ekranın üst kenarına, ilk kullanımda ortaya götür.
- Görev çubuğu gizlendiğinde altta kalan boşluk algılanırsa büyütülmüş pencereler ekranın altına kadar genişler. Çıkışta çalışma alanı geri yüklenir.
- Açılışta Core Shift logosu 1,5 saniye görünür. Bu seçeneği ayarlardan kapatabilirsin.

**Güncelleme** için önce çalışan Core Shift sürümünden çık. Yeni ZIP’in içindekileri mevcut uygulama klasörüne çıkarıp uygulamayı yeniden aç. Tercihlerin kullanıcı profilinde saklanır.

## İlk çalıştırma

1. ZIP dosyasını bir klasöre çıkar ve CoreShiftDesktop.exe dosyasını aç.
2. Fareyi ekranın alt kenarına götür. Bir uygulamayı sabitlemek için simgesine sağ tıkla veya EXE dosyasını çubuğa sürükle.
3. Boyut, renk ve otomatik gizleme seçenekleri için Core Shift simgesine sağ tıklayıp **Görünüm ve ayarlar** menüsünü aç.

**Windows görev çubuğu varsayılan olarak gizlenir.** Ayarlardan bunu kapatabilirsin. Normal çıkışta görev çubuğu geri gelir. Gerekirse Ctrl + Alt + F12 veya CoreShiftDesktop.exe --restore komutunu kullan.

## Günlük kullanım

| İşlem | Kısayol |
| --- | --- |
| Ses çıkışını değiştir | Hoparlöre tıkla ve cihazı seç. Windows’un medya ve iletişim çıkışları birlikte değişir. |
| Sesi ayarla | Hoparlör üzerinde tekerleği çevir. Orta tık sesi kapatır veya açar. |
| Aynı uygulamanın pencereleri arasında geç | Simgeye tekrar tıkla veya sağ tıklayıp pencere başlığını seç. Alt + Tab çalışmaya devam eder. |
| Takvime bak | Fareyi üst kenarda çentiğin bulunduğu yere götür ve tarihe tıkla. Tekerlekle ay değiştir. |
| Paneli küçült | Fareyi uzaklaştır veya sağ üstteki × düğmesine tıkla. |

## Kaynak kullanımı ve kapsam

C++17, Win32 ve GDI ile çalışır. WebView2 veya Node.js gerektirmez. Arayüz tek yerleşik süreçte çalışır.

Bir bilgisayarda v1.3.0 için alınan tek ölçümde özel çalışma kümesi 1,70 MiB, paylaşılan sayfalar dahil çalışma kümesi 15,78 MiB idi. Sonuç açık pencerelere, simgelere ve ekran ölçeğine göre değişir.

Uygulama birincil ekrana yöneliktir. Takvim çevrimdışıdır ve etkinlik eşitlemez. Bazı kısayollar Windows panellerini açar.

## Kaynaktan derleme

Windows x64 üzerinde MinGW-w64 araçlarını kur. g++ ve windres PATH içinde olmalı. Kaynak klasöründe PowerShell ile çalıştır.

~~~powershell
.\build.ps1
Start-Process .\CoreShiftDesktop.exe -ArgumentList '--test' -Wait -NoNewWindow
~~~

Ses testi etkin bir çıkış cihazı gerektirir.

İndirilen ZIP için SHA-256 değeri

~~~text
D894252D21D01860B688C13D39DE25A6AF43B62485784E8C75AC22DFEA07DBDF
~~~

## Lisans ve katkı

Kaynak kod [GPL-3.0-only](LICENSE) kapsamındadır. Ses çıkışı seçiminde [kua8 tarafından geliştirilen Nectar 1.11.0](https://github.com/kua8/Nectar/tree/v1.11.0) projesindeki PolicyConfig yaklaşımından yararlanıldı. Önizlemedeki üçüncü taraf uygulama simgeleri ilgili sahiplerine aittir.

