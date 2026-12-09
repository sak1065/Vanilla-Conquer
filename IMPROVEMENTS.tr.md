# Red Alert iyileştirmeleri (`ra-improvements` dalı)

[English](IMPROVEMENTS.md)

Bu daldaki değişikliklerle ilgili notlar. VanillaRA (`vanillara`) için geçerlidir; görüntü
değişiklikleri SDL2 ve SDL3 sürümleri içindir. Ayarlar kullanıcı veri klasöründeki `redalert.ini`
dosyasına yazılır (macOS'ta: `~/Library/Application Support/Vanilla-Conquer/vanillara/`).
Yeni ayarların hepsi varsayılan olarak oyunun orijinal davranışını korur; tek istisna,
varsayılanı `sharp` olan ölçekleyicidir.

## Oynanış

### Üretim sırası

- Fabrika meşgulken piyade, araç, uçak ve gemi sıraya alınabilir: yan menüdeki simgeye
  tekrar tıklaman yeterli. Her fabrika türü için en fazla 9 birlik bekleyebilir.
- Shift ile tıklamak tek seferde 5 birlik sıraya alır.
- Simgenin üzerinde o birlikten kaç tanesinin üretimde ve sırada olduğu yazar.
- Sağ tık önce sıradaki son birliği çıkarır. Sırada birlik kalmayınca sağ tık eskisi gibi
  üretimi önce durdurur, sonra iptal eder.
- Binalar sıraya alınmaz.

### Saldırarak ilerleme (attack-move)

`Z` tuşunu basılı tutup bir hedef noktaya tıkla. Seçili birlikler oraya giderken yolda
karşılaştıkları düşmanlarla savaşır. Tuş basılıyken imleç, seçili birliklerin bu emri alıp
alamayacağını gösterir. Tuş, `[SDLHotkeys]` bölümündeki (Windows'ta `[WinHotkeys]`)
`KeyAttackMove` ayarıyla tuş kodu olarak değiştirilebilir.

### Can çubukları ve göstergeler

```ini
[Options]
HealthBars=Selected    ; Selected (orijinal), Damaged veya Always
AlwaysShowPips=no      ; yük, maden miktarı gibi göstergeler, birlik seçilmeden de görünür
```

Başka oyuncuların birliklerinin can çubukları yalnızca görebildiğin hücrelerde çizilir;
böylece savaş sisinin gizlediği şeyleri ele vermez.

## Görüntü (SDL2 ve SDL3)

```ini
[Video]
Scaler=sharp           ; sharp, xbr ya da bir SDL ölçekleme kalitesi: nearest, linear, best
IntegerScaling=no      ; yalnızca tam sayı katlarıyla büyütme, oyunun etrafında boşluk kalır
GameScale=0            ; 1-8: ekran boyutuna göre geniş görünüm (0 = kapalı)
GameWidth=0            ; oyun pikseli cinsinden sabit boyutlu geniş görünüm (0 = kapalı)
GameHeight=0
```

- **Yüksek çözünürlük (High-DPI):** Retina ekranlarda oyun ekranın tam çözünürlüğünde çizilir.
- **Keskin ölçekleme (sharp):** görüntü önce en yakın komşu yöntemiyle tam sayı katına
  büyütülür, sonra pencere boyutuna yumuşak ölçeklenir. Pikseller hem keskin kalır hem de
  eşit boyutta görünür.
- **xBR ölçekleme (`Scaler=xbr`):** birliklerin, binaların, arazinin ve yazıların kenarlarını
  yumuşatır; oyun pikselleri kare kare görünmez. Görüntü xBR piksel sanatı büyütücüsüyle 2, 3
  ya da 4 kat büyütülür, sonra pencere boyutuna yumuşak ölçeklenir. İşlemcinin birden çok
  çekirdeğinde çalışır ve Apple M serisi bir Mac'te kare başına 1-2 ms sürer. Binaların
  gölgesi gibi kumlanmış dokular hafif kıvrımlı görünür. Pencere oyundan büyük değilse bunun
  yerine keskin ölçekleme kullanılır.
- **Geniş görünüm:** oyun sırasında oyun ekranı 640x400'den büyük olabilir, böylece savaş
  alanının daha büyük bir kısmı görünür. Yan menü ekranın sağ kenarına taşınır.
  - `GameWidth`/`GameHeight` boyutu doğrudan belirler: 640x400'den 2560x1600'e kadar.
  - `GameScale` ise boyutu ekrana ya da pencereye göre hesaplar, böylece birlikler ekranda
    aynı büyüklükte kalır: oyun boyutu = nokta cinsinden ekran boyutu / ölçek. Örneğin
    1512x982 bir ekranda `GameScale=2`, 752x490 boyutunda bir oyun ekranı verir.
  - `GameWidth`/`GameHeight` ayarlıysa `GameScale`'den önce gelir.
  - Geniş görünüm yalnızca tek oyunculu ve skirmish oyunlarda kullanılır. Menüler, ara
    videolar ve ağ oyunları 640x400 kalır. Görünümden küçük haritalarda görünümün geri kalanı
    siyahtır.

## Görev metinlerinin çevirisi

```ini
[Language]
Language=Turkish       ; English (varsayılan, oyun verisinden) veya Turkish
```

- Kampanyanın görev özetleri (`MISSION.INI`) ve görev mesajları (`TUTORIAL.INI`)
  `lang/mission_tr.ini` ve `lang/tutorial_tr.ini` dosyalarından okunur. Menüler, birlik
  adları ve diğer arayüz yazıları İngilizce kalır.
- Dosyalar şu sırayla aranır: kullanıcı veri klasöründeki, oyun veri klasöründeki ve
  programın yanındaki `lang/` klasörü; macOS'ta ayrıca uygulama paketinin içi
  (`Contents/Resources/lang`). Bu sayede kullanıcı veri klasörüne konan düzenlenmiş bir kopya,
  oyunla gelen dosyanın önüne geçer.
- Biçim (UTF-8):
  - Görev özetinin bölüm adı senaryo dosyasının adıdır, örneğin `[SCG01EA]`. Satırları
    boşlukla birleştirilir, `@` yeni satır başlatır. Bir özeti yaklaşık 500 karakterin altında
    tut.
  - Mesajlar `[Tutorial]` bölümünde numaralı satırlardır; her biri en fazla 127 karakter.
  - `;` kullanma: açıklama satırı başlatır.
- Oyunun yazı tipinde olmayan ı, İ, ş, Ş, ğ ve Ğ harfleri, aynı yazı tipindeki benzer
  harflerden üretilir ve `GRAD6FNT.FNT`'nin bir kopyasına, kod sayfası 857'deki yerlerine
  eklenir. ç, ö, ü, â, î ve û yazı tipinde zaten var. Yazı tipinde olmayan diğer karakterler
  `?` olarak görünür.

## Ağ güvenliği ve sağlamlık

- Çok oyunculu oyunda diğer oyunculardan gelen komutlar çalıştırılmadan önce kontrol edilir:
  taraf numarası, üretim numaraları, görev ve hedefler. Bozuk paketler yok sayılır.
- AddressSanitizer ve UndefinedBehaviorSanitizer ile bulunan hatalar düzeltildi; örneğin
  PKStraw/PKPipe yıkıcıları ve `1L << type` kaydırmaları (artık `Structure_Flag()`).
- Yazı çizimi, yazı tipinde karşılığı olmayan karakter kodlarını atlar. Oyunun hiçbir yazı
  tipinde 256 kodun hepsi için tablo yok; bu yüzden bu karakterler (örneğin ağ sohbetinde)
  eskiden yazı tipinin sonunu aşarak okunuyordu.

## Kod güncellemeleri

- **SDL3:** oyun SDL2 yerine SDL3 ile de derlenebilir (`-DSDL3=ON`). SDL3 arka ucunun görüntü
  özellikleri aynıdır: yüksek DPI, sharp ve xBR ölçekleyicileri, geniş görünüm, tam sayı
  ölçekleme, donanım ve yazılım imleci. Klavye, fare ve oyun kumandası da aynı şekilde çalışır.
  Ayarlar değişmez; SDL3, SDL2 ile aynı tuş kodlarını kullanır. Varsayılan SDL2 olarak kalır,
  çünkü CI görüntülerinde ve birçok Linux dağıtımında SDL3 henüz yok. (macOS'ta Homebrew'un
  SDL2'si zaten SDL3 üzerinde çalışan bir uyumluluk katmanıdır.)
- xBR ölçekleyicisi opak pikseller üretir. Eskiden alfa baytları 0'dı; bazı pencere sistemleri
  bunu saydam gösterebilir.
- Kod C++17 ile derlenir. C++17'nin artık kabul etmediği `register` anahtar sözcüğü kaldırıldı.
- Derlenen tüm kod (Red Alert, Tiberian Dawn, ortak kod, araçlar ve remaster DLL kodu)
  `sprintf`/`vsprintf` yerine `snprintf`/`vsnprintf` kullanır. Boyut, hedef dizinin boyutudur;
  `new` ile ayrılan tamponlarda ise ayrılan boyuttur. Sığmayan metin tamponun sonunu aşarak
  yazılmaz, kısaltılır. macOS derleyicisi de artık `sprintf` için uyarı vermez (yaklaşık 300
  uyarı). Hiç derlenmeyen koddaki çağrılar (`#if 0` blokları, eski Westwood Online kodu)
  değiştirilmedi.
- Takım türlerinin ve tetikleyicilerin INI satırlarını (Red Alert) ve senaryo dosya adlarını
  (Tiberian Dawn) oluşturan fonksiyonlar artık tamponun boyutunu da alır.
- Tiberian Dawn: ağ diyaloğundaki kredi kutusu 4 hane alır. 9999'un üstündeki krediler
  (null-modem diyaloğu 10000'e izin verir) artık 9999 ile sınırlanır. Eskiden bu sayı kutunun
  tamponunun sonunu 1 bayt aşarak yazılıyordu.
- İki oyunda da kayıt açıklamaları daha güvenli işlenir.
  - Kaydetme ekranında bir oyun seçilince listedeki metin ("(Allies) " ve açıklama) sınırsız
    olarak 40 ya da 44 baytlık bir tampona kopyalanıyordu. Red Alert'te 39 karakterlik bir
    açıklama bile tamponu taşırıyordu. Artık önce "(...)" öneki atlanır; kopya sınırlıdır ve
    edit kutusunun aldığı 39 karakterde kesilir.
  - Kayıt listesi her kayıt dosyasının açıklamasını daha güvenli okur. Açıklaması 2
    karakterden kısa olan ya da sonu olmayan bozuk bir kayıt dosyası, oyunun açıklama
    tamponunun dışını okumasına veya oraya yazmasına artık yol açmaz. Dosya okunamazsa
    listede bellekte kalan eski veri yerine boş bir açıklama görünür.
  - Kaydederken açıklama 40 karakterde kesilir; böylece CR/LF ve son baytlar her zaman sığar.
    Tiberian Dawn'da 41 veya daha uzun bir açıklama CTRL-Z baytını tamponun 1 bayt dışına
    yazıyordu ve yığında kalan baytlar kayıt dosyasına yazılıyordu.
  - Listedeki "Boş yer" ve "(eski)" metinleri de sınırlı kopyalanır; böylece uzun bir çeviri
    liste girdisini taşıramaz.
- `strtrim` (ortak kod), yalnızca boşluktan oluşan bir metnin sonundan bir bayt öteye
  yazıyordu. Böyle bir metin artık yalnızca boşaltılır. Bu, `strtrim` kullanan INI ve satır
  okuma kodunu da korur.

## macOS uygulaması

`tools/macos/make_app.sh`, `build-app/VanillaRA.app` uygulamasını oluşturur: Homebrew'un SDL3
ve OpenAL (openal-soft) kütüphaneleriyle bir Release derlemesi. Kütüphaneler ve simge
uygulamanın içindedir, bu yüzden uygulama derleme klasörü olmadan çalışır. `--install` ile
uygulama `~/Applications` klasörüne de kopyalanır. Betik için Xcode komut satırı araçları,
CMake ve `brew install sdl3 openal-soft` gerekir. Uygulama yalnızca derlendiği Mac için
imzalanır.

## Geliştirme araçları

Bunlar yalnızca `-DVC_DEV_TOOLS` ile derlenir ve ortam değişkenleriyle kontrol edilir:

| Değişken | Etkisi |
| --- | --- |
| `VC_CAPTURE_DIR` | Belirli aralıklarla bu klasöre ekran görüntüsü (BMP) kaydeder. |
| `VC_CAPTURE_INTERVAL` | Ekran görüntüleri arasındaki saniye (varsayılan 5). |
| `VC_NOMOVIES` | Bütün ara videoları atlar. |
| `VC_SCENARIO` | Bu görevle başlar, örneğin `SCG05EA.INI`. |
| `VC_SHOW_BRIEFING` | Görev başlarken görev özetini her zaman gösterir. |
