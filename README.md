# Dinamik Ada

Dinamik Ada, Windows 10/11 için Türkçe, x64 masaüstü adasıdır. Medya, saat, hava durumu, sistem durumu, oyun ve gizlilik göstergelerini tek bir küçük arayüzde toplar.

## Gerekenler

- Windows 10 veya Windows 11, 64 bit
- Kaynaktan derleme için x64 Windhawk Clang toolchain'i
- Kurulum paketi oluşturmak için Inno Setup 6

Uygulamanın kullandığı `libc++.whl` ve `libunwind.whl` çalışma zamanı dosyaları `native-port/` içindedir.

## Hazır kurulum (Windows x64)

Format sonrası kuruluma başlamak için [v1.0.0 Release sayfasından](https://github.com/ckyusuf46/dinamik-ada/releases/tag/v1.0.0) `DinamikAda-Kurulum.exe` dosyasını indirin ve çalıştırın. Kurulum kullanıcı hesabına yapılır; yönetici izni gerektirmez. İsteğe bağlı olarak aynı sayfadaki `SHA256SUMS.txt` ile EXE'nin bütünlüğünü doğrulayabilirsiniz.

## Derleme ve kurulum paketi

1. Depoyu klonlayın.
2. `native-port/build.ps1` ile x64 uygulamayı derleyin. Derleyici standart Windhawk konumunda değilse `-CompilerPath` verin.
3. Inno Setup 6 ile `installer/DinamikAda.iss` betiğini derleyin. Paket `outputs/DinamikAda-Kurulum.exe` olarak çıkar.
4. Kurulum dosyasını çalıştırıp sihirbazı izleyin.

```powershell
powershell -ExecutionPolicy Bypass -File .\native-port\build.ps1
```

Paketleme komutu (Inno Setup 6 standart kurulumu):

```powershell
& 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe' .\installer\DinamikAda.iss
```

## Oyun ping hedefleri

Kurulumdan sonra hedefleri `%LOCALAPPDATA%\Programs\Dinamik Ada\ping_targets.json` dosyasında düzenleyin. Uygulama öndeki oyunun EXE adına göre IP seçer; eşleşme yoksa `default` hedefini kullanır. Rocket League için `auto`, mevcut `Launch.log` (`GameURL`) ping davranışını korur.

Örnek `ping_targets.json`:

```json
{
  "default": "1.1.1.1",
  "RocketLeague.exe": "auto",
  "VALORANT-Win64-Shipping.exe": "8.8.8.8"
}
```

## Kullanım

Kurulum sihirbazını tamamladıktan sonra Başlat menüsündeki **Dinamik Ada** kısayolunu kullanın. Ayarlar ve özellikler için [`native-port/KULLANIM.md`](native-port/KULLANIM.md) dosyasına bakın.
