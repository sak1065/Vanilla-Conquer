# Red Alert iyileştirmeleri (`ra-improvements` dalı)

[English](IMPROVEMENTS.md)

Bu daldaki değişikliklerle ilgili notlar. VanillaRA (`vanillara`) için geçerlidir; görüntü
değişiklikleri SDL2 sürümü içindir. Ayarlar kullanıcı veri klasöründeki `redalert.ini`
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

## Görüntü (SDL2)

```ini
[Video]
Scaler=sharp           ; sharp ya da bir SDL ölçekleme kalitesi: nearest, linear, best
IntegerScaling=no      ; yalnızca tam sayı katlarıyla büyütme, oyunun etrafında boşluk kalır
GameScale=0            ; 1-8: ekran boyutuna göre geniş görünüm (0 = kapalı)
GameWidth=0            ; oyun pikseli cinsinden sabit boyutlu geniş görünüm (0 = kapalı)
GameHeight=0
```

- **Yüksek çözünürlük (High-DPI):** Retina ekranlarda oyun ekranın tam çözünürlüğünde çizilir.
- **Keskin ölçekleme (sharp):** görüntü önce en yakın komşu yöntemiyle tam sayı katına
  büyütülür, sonra pencere boyutuna yumuşak ölçeklenir. Pikseller hem keskin kalır hem de
  eşit boyutta görünür.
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

## Geliştirme araçları

Bunlar yalnızca `-DVC_DEV_TOOLS` ile derlenir ve ortam değişkenleriyle kontrol edilir:

| Değişken | Etkisi |
| --- | --- |
| `VC_CAPTURE_DIR` | Belirli aralıklarla bu klasöre ekran görüntüsü (BMP) kaydeder. |
| `VC_CAPTURE_INTERVAL` | Ekran görüntüleri arasındaki saniye (varsayılan 5). |
| `VC_NOMOVIES` | Bütün ara videoları atlar. |
| `VC_SCENARIO` | Bu görevle başlar, örneğin `SCG05EA.INI`. |
| `VC_SHOW_BRIEFING` | Görev başlarken görev özetini her zaman gösterir. |
