# Kıyı Defteri

- **Tek başına oyna:** `Oyna.bat`
- **Birlikte oyna:** Biri `Oyna-Kur.bat` açar. Onda **sokak veya oda görününce** diğerleri `Oyna-Katil.bat` açar. En fazla 4 kişi, aynı ağ. Denemek için aynı bilgisayarda da açılır. Kuran oyun açılmadan katılınırsa 20 saniye sonra bağlantı düşer, pencereyi kapatıp yeniden dene.
- **Baştan başla:** Kısayola `-YeniOyun` ekle. Kayıt: `Saved/SaveGames/Kiyi.sav`.
- **Editörde aç:** `KiyiDefteri.uproject` (Unreal 5.8).

## İlk kurulum (depodan indirince)

1. Unreal Engine 5.8, C++ derleme araçları ve Git LFS gerekir.
2. `powershell -ExecutionPolicy Bypass -File Tools\manken_al.ps1` Epic'in hazır mankenini motordan kopyalar. Lisansı gereği depoda yoktur, onsuz karakterler görünmez.
3. `powershell -ExecutionPolicy Bypass -File Tools\test.ps1 -Grup Tek` projeyi derler ve sınar.

Motor başka klasördeyse betiklere `-Engine "...\UE_5.8\Engine"` ver, `Oyna*.bat` içindeki yolu değiştir.

## Tuşlar

WASD yürü, fare bak, Shift koş, Boşluk zıpla, C çömel, E kullan, F koliyi bırak, V omuz kamerası, Tab üstündekiler, Esc menü, 1-9 seçenek.
Geliştirici: T sonraki gün bölümü, F3 süreölçer ve yer adları. Konsolda `KDZaman 1380` saati, `KDYagmur 1` yağmuru ayarlar.

## Geliştirme

- **Test:** `powershell -ExecutionPolicy Bypass -File Tools\test.ps1 -Grup Tek` (yaklaşık 40 sn). Diğer gruplar: `Coop`, `Goruntu`, `Hepsi`.
- **Harita:** `Tools\harita.ps1` haritayı ve malzemeleri sıfırdan kurar, `-Model` modelleri de üretir. **Editörde haritada elle yaptığın değişiklikler silinir.**
- **Denge sayıları:** `Config/DefaultGame.ini`, `[/Script/KiyiDefteri.KDRules]`.
- **Yerler ve planlanan süreler:** `Content/Data/EskiRihtim.json`.
- **Varlık kaynakları:** `VARLIKLAR.md`.
