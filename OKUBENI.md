# Kıyı Defteri

- **Oyna:** `Oyna.bat` ana menüyü açar. Tek oyunculu, ortak oyun kurma, katılma ve kayıt yükleme oradadır.
- **Birlikte oyna:** Biri "Ortak oyun kur" der, diğerleri aynı ağda "Oyuna katıl" listesinden girer. En fazla 4 kişi. Listede çıkmazsa kuranın adresi yazılır. Windows güvenlik duvarı sorarsa "Özel ağlar" yeterlidir.
- **Steam ile dene:** `Oyna-Steam.bat`. Steam açık olmalı, henüz gerçek hesapla denenmedi.
- **Menüsüz açılış:** `Oyna-Kur.bat` ve `Oyna-Katil.bat` durur, hızlı deneme içindir.
- **Atmosfer sahnesi:** `Oyna-Sahne.bat` yağmurlu geceyi açar. Başka sahne: `Oyna-Sahne.bat acik_gun`, `firtina`, `sisli_sabah`. Kayıt yapmaz.
- **Baştan başla:** Menüde kayıt yerini seçip "Baştan başla" de. Kayıtlar: `Saved/SaveGames/Kiyi.sav`, `Kiyi2.sav`, `Kiyi3.sav`.
- **Arkadaşına ver:** `powershell -ExecutionPolicy Bypass -File Tools\paket.ps1` Unreal gerektirmeyen oyunu `Saved/Paket/KiyiDefteri/Windows` klasörüne üretir. Klasörün tamamını gönder. Steam bu pakette yoktur.
- **Editörde aç:** `KiyiDefteri.uproject` (Unreal 5.8).

## İlk kurulum (depodan indirince)

1. Unreal Engine 5.8, C++ derleme araçları ve Git LFS gerekir.
2. `powershell -ExecutionPolicy Bypass -File Tools\manken_al.ps1` Epic'in hazır mankenini motordan kopyalar. Lisansı gereği depoda yoktur, onsuz karakterler görünmez.
3. `powershell -ExecutionPolicy Bypass -File Tools\test.ps1 -Grup Tek` projeyi derler ve sınar.

Motor başka klasördeyse betiklere `-Engine "...\UE_5.8\Engine"` ver, `Oyna*.bat` içindeki yolu değiştir.

## Tuşlar

WASD yürü, fare bak, Shift koş, Boşluk zıpla, C çömel, E kullan, F koliyi bırak, V omuz kamerası, Tab üstündekiler, Esc menü, 1-9 seçenek.
Geliştirici: T sonraki gün bölümü, F3 süreölçer ve yer adları. Konsolda `KDZaman 1380` saati, `KDYagmur 1` yağmuru, `KDSis 1` sisi, `KDHava firtina` havayı, `KDSahne acik_gun` sahneyi, `KDKalite 0-3` kaliteyi ayarlar. F4 sinematik görünüm.

## Geliştirme

- **Test:** `powershell -ExecutionPolicy Bypass -File Tools\test.ps1 -Grup Tek` (yaklaşık 2 dk). Diğer gruplar: `Coop`, `Oturum`, `Ag` (kötü bağlantı), `Goruntu`, `Hepsi`. `Coop`, `Oturum` ve `Ag` aynı anda çalıştırılmaz.
- **Harita:** `Tools\harita.ps1` haritayı sıfırdan kurar. `-Model` modelleri, `-Malzeme` malzeme ve yağmur efektlerini, `-Ses` ortam seslerini de üretir. Giydirme `cevre_kur.py` içindedir. **Editörde haritada elle yaptığın değişiklikler silinir.**
- **Hava ve ışık:** `Content/Data/Hava.json`. Yedi durum, haftalık takvim, günün ışığı.
- **Görüntü ve ölçüm:** `Tools\atmos.ps1 -Kip AtmosShot`, `AtmosTest` veya `AtmosPerf`, boy için `-En 2560 -Boy 1440`.
- **Denge sayıları:** `Config/DefaultGame.ini`, `[/Script/KiyiDefteri.KDRules]`.
- **Yerler ve planlanan süreler:** `Content/Data/EskiRihtim.json`.
- **NPC'ler:** `Content/Data/NPC/`. Program, konuşma, sipariş, rütbe ve olaylar burada. Yazım hatası günlükte `NPC VERI` diye çıkar.
- **Ekonomi ve işletme:** `Content/Data/Ekonomi.json`. Meslek, malzeme, ürün, ekipman, seviye, müşteri siparişleri, triportör ve devriye burada. Hatalı veri günlükte `EKONOMI VERI` diye çıkar.
- **Kendi yönetim ekranın:** `KDBizWidget` sınıfından Widget Blueprint türet, `DefaultGame.ini` içine `[/Script/KiyiDefteri.KDHUD]` altında `BizScreen=/Game/UI/WBP_Isletme.WBP_Isletme_C` yaz.
- **Varlık kaynakları:** `VARLIKLAR.md`.
