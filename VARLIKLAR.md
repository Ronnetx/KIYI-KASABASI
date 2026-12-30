# Varlık kaynakları ve lisans

| Varlık | Kaynak | Lisans | Durum |
|---|---|---|---|
| `Content/Characters/Mannequins` (iki manken, yürüme, koşma, zıplama, durma) | Unreal Engine 5.8, `Templates/TemplateResources/High/Characters` | Unreal Engine lisans sözleşmesi. Motorla yapılan oyunda kullanılır, ayrı satılamaz. Yayından önce sözleşme metnini oku | **Geçici**, özel karakterle değişecek. Depoda yok, `Tools/manken_al.ps1` getirir |
| `Content/Models/SM_*`, `BlenderSources/*.glb` | `Tools/model_uret.py`, `Tools/cevre_uret.py` | Projeye ait | **Geçici**, sade geometri |
| `Content/Materials/*` | `Tools/malzeme_kur.py`, `Tools/harita_kur.py` | Projeye ait | Kalıcı temel, doku kullanmaz |
| `Content/FX/NS_*` | `Tools/efekt_kur.py`, motorun Niagara çeşme şablonundan | Unreal Engine lisans sözleşmesi | Kalıcı temel |
| `Content/Audio/S_*` | `Tools/ses_uret.py`, kodla üretilen ses | Projeye ait | **Geçici**, gerçek kayıtla değişecek |
| Bulut malzemesi | Motorun `EngineSky/VolumetricClouds` örneği | Unreal Engine lisans sözleşmesi | Kalıcı |
| Yazı tipi | Motorun yerleşik yazı tipi | Motorla gelir | Geçici |

İnternetten indirilmiş model, doku veya ses yok.
