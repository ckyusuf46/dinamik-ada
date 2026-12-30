# Dinamik Ada — kullanım kılavuzu

## Kurulum ve başlatma

`DinamikAda-Kurulum.exe` dosyasını çalıştırıp Türkçe kurulum adımlarını izleyin. Uygulamayı Başlat menüsündeki **Dinamik Ada** kısayolundan açabilirsiniz. Ayarlar için **Dinamik Ada Ayarları** kısayolu bulunur. Uygulama simgesi bildirim alanına eklenmez.

Ada üzerinde sağ tıklayın. Açılan ana menüde yalnızca iki seçenek vardır:

- **Adayı kapat:** Uygulamayı kapatır.
- **Daha fazla seçenek:** Tema, görünüm, medya, sözler, odak sayacı ve diğer mevcut ada menülerini açar. Ayarlar penceresine buradan ulaşabilirsiniz.

## Medya ve şarkı sözleri

Spotify ve Windows medya oturumu sağlayan uyumlu uygulamalarda çalan parça ve sanatçı adı küçük hapta gösterilir. Hap yalnızca yatayda, metne göre genişler; parça duraklatılınca metin kaybolur ve hap küçülür. Albüm kapağı medya oturumundan alınır, kapak sağlanmazsa uygulama simgesi kullanılır. Küçük hapta albüm kapağı ve ilerleme çubuğu açılmaz.

Şarkı sözleri varsayılan olarak LRCLIB üzerinden aranır ve yerel önbelleğe kaydedilir. Söz sağlayıcısında bulunmayan parçaların sözleri gösterilemeyebilir. Ağ olmadığında önbellekte bulunan sözler kullanılabilir.

## Ayarlar

Ayarlar tek sayfada, dikey kaydırılabilir kategoriler halinde sunulur. **Ada boyutu** sürgüsü genel ölçeği 0,70×–1,60× arasında değiştirir. **Hava durumu şehri** alanına şehir adı yazabilirsiniz; örneğin `İstanbul`. Boş bırakılırsa `wttr.in` otomatik konum kullanır. Şehir ve diğer seçenekler **Kaydet ve uygula** ile etkinleşir.

Ayarlar `%LOCALAPPDATA%\Dinamik Ada\ayarlar.ini` dosyasında saklanır; düzenlemek için Not Defteri kullanmanız gerekmez. Hata tanıları `%LOCALAPPDATA%\Dinamik Ada\dinamik-ada.log` dosyasına yazılır.

## Oyun Modu

Oyun Modu odaktaki oyun algılandığında görünür ve masaüstüne dönünce normal görünüme geçer. Rocket League maç ölçümü önceliklidir. Ölçüm yoksa genel internet gecikmesi kullanılır. Kart yalnızca milisaniye değerini gösterir. Genel değer `1.1.1.1` hedefinin gecikmesidir ve maç pingine eşit olmayabilir. Her iki ölçüm de başarısızsa `—` görünür.


Tam ekran algısı oyun penceresinin monitör sınırlarına birkaç piksellik toleransla bakar. Normal büyütülmüş uygulamalar tam ekran oyun sayılmaz. Medya vurgu rengi varsayılan olarak Windows rengini kullanır; böylece parça değiştikçe albüm kapağı renginden dolayı vurgu değişmez. Ayarlar > Temalar ve renkler > Vurgu rengi kaynağı bölümünden kapak görseli veya özel renk seçilebilir.

## Özellik kapsamı

Kaynak depodaki modüller: medya denetimleri ve kapak; saat/takvim; hava durumu; pil/güç; mikrofon/kamera gizlilik göstergeleri; ses/parlaklık uyarıları; Caps/Num Lock; USB/Bluetooth; Windows bildirimleri ve Rahatsız Etmeyin; dosya tepsisi; pano önizlemesi; odak sayacı; şarkı sözleri/eşitleme/önbellek; şarkı tanıma; hızlı arama; donanım ve oyun katmanı; tema/şeffaflık; otomatik gizleme; kısayollar ve çoklu ekran.

Bazı modüller belirli donanım, Windows izinleri veya ağ bağlantısı gerektirir. Doğrulama durumu `TEST_RAPORU.md` içinde BAŞARILI, BAŞARISIZ ve TEST EDİLEMEDİ olarak ayrı ayrı işaretlenmiştir.
