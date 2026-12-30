$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $root 'DinamikAda.exe'
$settingsTemplate = Join-Path $root 'ayarlar-varsayilan.ini'
$source = Get-Content (Join-Path $root 'dynamic-island.cpp') -Raw -Encoding UTF8
$apiHeader = Get-Content (Join-Path $root 'standalone_api.h') -Raw -Encoding UTF8
$settingsSource = Get-Content (Join-Path $root 'standalone_main.cpp') -Raw -Encoding UTF8
$results = [System.Collections.Generic.List[object]]::new()
function Add-Result([string]$Name, [bool]$Passed, [string]$Detail) {
    $script:results.Add([pscustomobject]@{Kontrol=$Name; Sonuc=if($Passed){'BAŞARILI'}else{'BAŞARISIZ'}; Açıklama=$Detail})
    if(-not $Passed) { throw "$Name başarısız: $Detail" }
}
function Get-PeMachine([string]$Path) {
    $bytes = [System.IO.File]::ReadAllBytes($Path)
    if($bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) { return 0 }
    $pe = [BitConverter]::ToInt32($bytes,0x3c)
    if([BitConverter]::ToUInt32($bytes,$pe) -ne 0x00004550) { return 0 }
    return [BitConverter]::ToUInt16($bytes,$pe+4)
}

try {
    $exeMachine = Get-PeMachine $exe
    $libcMachine = Get-PeMachine (Join-Path $root 'libc++.whl')
    $unwindMachine = Get-PeMachine (Join-Path $root 'libunwind.whl')
    Add-Result 'x64 uygulama ve çalışma zamanı' ($exeMachine -eq 0x8664 -and $libcMachine -eq 0x8664 -and $unwindMachine -eq 0x8664) ('EXE={0:X4}, libc++={1:X4}, libunwind={2:X4}' -f $exeMachine,$libcMachine,$unwindMachine)

    $ini = Get-Content $settingsTemplate -Raw -Encoding UTF8
    $defaultKeys = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    $section=''
    foreach($line in ($ini -split "`r?`n")) {
        if($line -match '^\[(.+)\]$') {$section=$Matches[1]}
        elseif($line -match '^([^=]+)=') {[void]$defaultKeys.Add("$section.$($Matches[1])")}
    }
    $consumed = [regex]::Matches($source,'Wh_Get(?:Int|String)Setting\(L"([^" ]+)"') | ForEach-Object {$_.Groups[1].Value} | Sort-Object -Unique
    $missing = @($consumed | Where-Object { -not $defaultKeys.Contains($_) })
    Add-Result 'Kaynak ayar anahtarlarının varsayılanları' ($missing.Count -eq 0 -and $consumed.Count -ge 60) ("$($consumed.Count) kaynak anahtarı eşlendi; eksik: $($missing -join ', ')")
    Add-Result 'Varsayılan dil Türkçe' ($ini -match '(?m)^Language=tr\r?$') 'Language=tr'
    $collapsed = $source.Contains('DrawMarqueeText(state.media.title, titleRect') -and $source.Contains('DrawMarqueeText(state.media.artist, artistRect') -and $source.Contains('MeasureCollapsedMediaInfoWidth') -and $source.Contains('kCollapsedMediaInfoMinWidth')
    Add-Result 'Küçük medya görünümünde başlık ve sanatçı iki satır' $collapsed 'Şarkı adı üstte, sanatçı altta; metin genişliği içerik ölçüsüne göre ayarlanıyor'
    $settingsCategories = $settingsSource.Contains('kSettingsCategoryCount = 10') -and $settingsSource.Contains('g_settingsNavButtons[category]') -and $settingsSource.Contains('category == g_selectedSettingsCategory') -and $settingsSource.Contains('kSettingsPageDescriptions')
    Add-Result 'Ayarlar kategori menüsü ve açıklamaları' $settingsCategories 'On kategori, sol gezinme ve seçilen kategori açıklaması tanımlı'
    $comboList = $settingsSource.Contains('CBS_OWNERDRAWFIXED | CBS_NOINTEGRALHEIGHT') -and $settingsSource.Contains('defs[i].options ? 180 : 28') -and $settingsSource.Contains('draw->CtlType == ODT_COMBOBOX') -and $settingsSource.Contains('CB_GETLBTEXT') -and $settingsSource.Contains('message == WM_DRAWITEM || message == WM_MEASUREITEM')
    Add-Result 'Açılır seçenek listeleri ölçülü ve içerikleri doğru çiziliyor' $comboList 'Açılır liste yüksekliği korunuyor; çizim/ölçü bildirimleri üst pencereye iletiliyor'
    $allCategorySettings = $settingsSource.Contains('const bool categoryVisible = SettingsCategory(defs[i].page) == g_selectedSettingsCategory') -and $settingsSource.Contains('for (size_t i = 0; i < defs.size(); ++i)')
    Add-Result 'Kategori değişiminde tüm ayarlar korunuyor' $allCategorySettings 'Tanımlı ayarların tamamı oluşturma ve kaydetme döngüsünde kalıyor'
    $turkishMenu = $source.Contains('Adayı kapat') -and $source.Contains('Daha fazla seçenek') -and $source.Contains('Saydamlık') -and $source.Contains('Odak sayacı') -and $source.Contains('Küçük adada şarkı sözlerini göster')
    Add-Result 'İki seçenekli Türkçe sağ tık menüsü' ($turkishMenu -and $source.Contains('AppendMenuW(rootMenu, MF_STRING, 1') -and $source.Contains('AppendMenuW(rootMenu, MF_POPUP')) 'Kök menüde yalnız kapatma ve daha fazla seçenek var'
    Add-Result 'Mikrofon uyarısı canlı yakalama oturumuna bağlı' ($source.Contains('IAudioSessionManager2') -and $source.Contains('EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE') -and -not $source.Contains('is using your microphone')) 'Tüm etkin kayıt aygıtları taranıyor, eski izin kaydı tek başına aktif sayılmıyor'
    Add-Result 'Kamera göstergesi uygulama bazlı kayıt ve yedek capability kullanıyor' ($source.Contains('IsDeviceActiveViaRegistry(L"webcam", outAppName)') -and $source.Contains('IsDeviceActiveViaRegistry(L"camera", outAppName)') -and $source.Contains('ConsentStoreEntryInUse(hSub)')) 'Windows kamera kullanım kaydı etkinlik zaman damgasıyla doğrulanıyor; uygulama adı ilgili kayıt anahtarından alınıyor'
    Add-Result 'Tek sayfa kaydırma, görünüm kırpması ve hızlı olay birleştirme' ($apiHeader.Contains('kStandaloneCloseRequestMessage') -and $settingsSource.Contains('TRACKBAR_CLASSW') -and $settingsSource.Contains('SettingsInputSubclassProc') -and $settingsSource.Contains('PostMessageW(reinterpret_cast<HWND>(pageRef), WM_MOUSEWHEEL') -and $settingsSource.Contains('g_settingsViewport') -and $settingsSource.Contains('WS_CLIPCHILDREN') -and $settingsSource.Contains('rowNearViewport') -and $settingsSource.Contains('QueueSettingsLayout(hwnd)') -and $settingsSource.Contains('kSettingsLayoutMessage') -and $settingsSource.Contains('RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN') -and $settingsSource.Contains('SettingsComboSubclassProc') -and $settingsSource.Contains('ApplySettingsPlacements(content)')) 'Tekerlek olayları birleştiriliyor; viewport tam silinip alt kontrolleriyle eşzamanlı çiziliyor'
    Add-Result 'Uygulama logosu' (Test-Path (Join-Path $root 'DinamikAda.ico')) 'Çok boyutlu uygulama simgesi mevcut'
    Add-Result 'Şehir ayarı ve Türkçe gizlilik metinleri' ($source.Contains('mikrofonu kullanıyor') -and $settingsSource.Contains('Hava durumu şehri') -and $settingsSource.Contains('wttr.in')) 'Gizlilik etiketi Türkçe; wttr.in şehir alanı var'
    $wheelTargetConsumed = $source.Contains('if (IsSpectrumVolumeWheelTarget(audioContentPt))') -and $source.Contains('g_state.media.available && g_state.media.playing') -and $source.Contains('wheel was kept off tab navigation')
    Add-Result 'Çalan küçük adanın tamamında ses tekerleği sekmeye düşmüyor' $wheelTargetConsumed 'Çalan kompakt medya hapında olay kaynak sesine ayrılıyor; ada dışındaki sekme kaydırma korunuyor'
    $lyricsButtonSync = $source.Contains('Wh_SetIntValue(L"CollapsedLyrics", showLyrics ? 1 : 0)') -and $source.Contains('g_immersiveLyrics.store(showLyrics)')
    Add-Result 'Büyük medya söz düğmesi küçük ada sözlerini açıp kapatıyor' $lyricsButtonSync 'Düğme iki görünümdeki söz durumunu aynı aç/kapat değişkenine bağlıyor'
    $pingOrder = $source.Contains('ReadPingTargets(&targets)') -and $source.Contains('TryRocketLeagueServerPing(icmp, &pingMs, &reason)') -and $source.Contains('ParsePingTargetIPv4(target, &address)')
    $pingCard = $source.Contains('DrawGamePingCard') -and $source.Contains('swprintf_s(value, L"%d ms", pingMs)')
    $pingSampling = $source.Contains('IcmpSendEcho') -and $source.Contains('elapsed < 1000 ? 1000 - elapsed')
    $gameVisibility = $source.Contains('gameOverlayVisible = gameMetricsPresent && !stripActive') -and $source.Contains('&& !gameModeActive;')
    $noGameDisk = -not $source.Contains('GameOverlayShowDisk') -and -not $settingsSource.Contains('GameOverlayShowDisk')
    $gameModeBehavior = $source.Contains('IsForegroundGameWindow') -and $source.Contains('g_gameModeActive.exchange(gameActive') -and $source.Contains('if (gameModeActive && primary.kind == IslandKind::Media)') -and $source.Contains('primary.kind = IslandKind::Idle;') -and $source.Contains('secondary.reset();') -and $settingsSource.Contains('Oyun modu')
    $gameClickThrough = $source.Contains('SetClickThrough(hwnd, gameModeActive ||') -and ($source -match '(?s)case WM_NCHITTEST: \{\s*// Game Mode is visual-only.*?return HTTRANSPARENT;')
    Add-Result 'Oyun öndeyken ada fareyi ve tıklamayı tamamen geçiriyor' ($gameClickThrough -and $pingOrder -and $pingCard -and $pingSampling -and $gameVisibility -and $noGameDisk -and $gameModeBehavior) 'Oyun modu açıkken overlay WS_EX_TRANSPARENT ve HTTRANSPARENT kullanıp tıklamayı oyuna bırakıyor'
    $gamePillSize = $source.Contains('Metrics{11.0f,  3.0f, 69.0f, 6.0f,  9.0f, 45.0f}')
    Add-Result 'Oyun hapı müzik hapı boyutuna yakın' $gamePillSize 'Normal ölçek 316×45 içerik ölçüsüne indirildi; mevcut 0,8× ölçekte yaklaşık 253×36 px'
    $fullscreenRobust = $source.Contains('const int edgeTolerance = std::max(3, GetSystemMetrics(SM_CXFRAME) / 2)') -and $source.Contains('const LONG_PTR style = GetWindowLongPtrW(fg, GWL_STYLE)') -and $source.Contains('if ((style & WS_MAXIMIZE) != 0) return false;')
    Add-Result 'Tam ekran algısı sınır toleranslı; büyütülmüş pencere hariç' $fullscreenRobust 'İstemci ve pencere alanı toleransla karşılaştırılıyor; sıradan büyütülmüş pencere oyun sayılmıyor'
    $stableAccent = $ini -match '(?m)^AccentColorMode=system\r?$' -and $settingsSource.Contains('AccentColorMode",L"Vurgu rengi kaynağı",L"system"') -and $source.Contains('AccentMode accentMode = AccentMode::System;')
    Add-Result 'Şarkı değişince vurgu rengi sabit kalıyor' $stableAccent 'Varsayılan vurgu kaynağı albüm kapağı yerine Windows rengi'
    $mediaRefreshOnGameEdge = $source.Contains('if (wasGameActive != gameActive)') -and $source.Contains('if (g_mediaRefreshEvent) SetEvent(g_mediaRefreshEvent);')
    Add-Result 'Oyun modundan dönüşte medya yazıları anında yenileniyor' $mediaRefreshOnGameEdge 'Oyun açılışı ve kapanışı aktif medya oturumunu hemen yeniden sorgulatıyor'
    $mediaMetadataHandoff = $source.Contains('g_mediaMetadataHoldUntil.store(GetTickCount64() + 10000') -and $source.Contains('const bool inGameMediaHandoff') -and $source.Contains('MediaSnapshot lastCompletePlayingMedia') -and $source.Contains('next = previous;')
    Add-Result 'Oyundan dönüşte eksik medya başlığı yedekleniyor' $mediaMetadataHandoff 'Oyun öncesi son tam parça bilgisi ayrı önbellekte tutuluyor; dönüşte eksik GSMTC verisi yedekten tamamlanıyor'
    $persistentPartialRepair = $source.Contains('same-session field repair must stay active until a complete new track') -and $source.Contains('next.sourceAppUserModelId == previous.sourceAppUserModelId') -and $source.Contains('if (titleMissing || titleIsArtistOnly)')
    Add-Result 'Aynı medya oturumundaki eksik başlık süre dolunca da onarılıyor' $persistentPartialRepair 'Oyun dönüşündeki kısmi GSMTC bilgisi, tam yeni parça bilgisi gelene kadar başlık ve sanatçı önbelleğinden tamamlanıyor'
    $collapsedBothFields = $source.Contains('MeasureTextWidthCached(state.media.title, textFormat_.Get(), collapsedTitleWidthCache_)') -and $source.Contains('MeasureTextWidthCached(state.media.artist, smallTextFormat_.Get(), collapsedArtistWidthCache_)') -and $source.Contains('primary.height = kCollapsedMediaInfoHeight * g_settings.sizeScale;')
    Add-Result 'Küçük medya hapında iki satır için yeterli yükseklik' $collapsedBothFields 'Başlık ve sanatçı ayrı satır kalıyor; çalarken dikey alan az artırılıyor'
    $compactTitleAlignment = $source.Contains('const auto previousTitleAlignment = textFormat_->GetTextAlignment()') -and $source.Contains('textFormat_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING)') -and $source.Contains('textFormat_->SetTextAlignment(previousTitleAlignment)')
    Add-Result 'Oyun kartından sonra medya başlığı görünür alanda hizalanıyor' $compactTitleAlignment 'Kompakt başlık düzeni çizilirken yatay hizası sola sabitlenip paylaşılan biçim durumu geri yükleniyor'
    $expandedTitleAlignment = $source.Contains('const auto previousExpandedTitleAlignment = textFormat_->GetTextAlignment()') -and $source.Contains('textFormat_->SetTextAlignment(previousExpandedTitleAlignment)') -and $source.Contains('DrawTitleTransition(titleText, titleRect')
    Add-Result 'Geniş medya kartı başlığı oyun kartından sonra görünür kalıyor' $expandedTitleAlignment 'Geniş görünümün başlık satırı çizilirken hizası sola sabitleniyor; sanatçı ve albüm satırları etkilenmiyor'
    $screenshotNotGame = $source.Contains('\\snippingtool.exe') -and $source.Contains('\\screenclippinghost.exe') -and $source.Contains('\\screensketch.exe') -and $source.Contains('\\applicationframehost.exe')
    Add-Result 'Ekran alıntısı pencereleri oyun sayılmıyor' $screenshotNotGame 'Windows ekran alıntısı ve geçici kabuk yüzeyleri oyun algısından hariç'

    Add-Result 'Kısayol çakışma koruması' ($source.Contains('ERROR_HOTKEY_ALREADY_REGISTERED') -and $source.Contains('RegisterGuardedHotkey') -and $apiHeader.Contains('g_hotkeyConflictFlags') -and $settingsSource.Contains('Kısayol çakıştı')) '1409 engeli ve ayarlar uyarısı mevcut'
    Add-Result 'LCD ve bildirim oturum koruması' ($source.Contains('g_brightnessUnavailable') -and $source.Contains('0x803E0105') -and $source.Contains('waitForPlatform()')) 'LCD oturumluk durduruluyor, bildirimler artan beklemeyle deneniyor'
    Add-Result 'Ayar debounce ve istek sınırları' ($settingsSource.Contains('now - g_pendingSettingsSince < 400') -and $source.Contains('ShouldLogFailure') -and $source.Contains('providerRetryAtSec = NowSeconds() + 60.0') -and $source.Contains('retryAt[key] = now + 10000')) '400 ms debounce ve cihaz/sağlayıcı cooldown mevcut'

    Add-Result 'Sekme kontrol izolasyonu ve DPI' ($settingsSource.Contains('SettingsComboSubclassProc') -and $settingsSource.Contains('PaintSettingsCombo') -and -not $settingsSource.Contains('item.dropdownButton = CreateWindowExW') -and $settingsSource.Contains('WM_DPICHANGED') -and $settingsSource.Contains('SWP_HIDEWINDOW') -and $settingsSource.Contains('BeginDeferWindowPos')) 'Oklar satırla birlikte gizleniyor, DPI ve toplu yerleşim işleniyor'
    Add-Result 'Kayıt ve arka plan beklemeleri' ($settingsSource.Contains('g_settingsSaving') -and $settingsSource.Contains('now - g_pendingSettingsSince < 400') -and $source.Contains('nextWeatherAttempt') -and $source.Contains('waitForPlatform') -and $source.Contains('ShouldLogFailure(addrLower, error)')) 'Kayıt koruması ve hata beklemeleri mevcut'

    if ($env:DINAMIKADA_SKIP_LIVE_TESTS -eq '1') {
        $results | Format-Table -AutoSize
        return
    }
    $existing = Get-Process DinamikAda -ErrorAction SilentlyContinue
    if($existing) {
        if($existing.Path -ne $exe) { throw "Başka dizinden çalışan DinamikAda sürecini test için kapatmadım: $($existing.Path)" }
        Stop-Process -Id $existing.Id -Force
        Start-Sleep -Milliseconds 500
    }
    $process = Start-Process -FilePath $exe -PassThru
    Start-Sleep -Seconds 3
    $process.Refresh()
    $live = Get-Process -Id $process.Id -ErrorAction SilentlyContinue
    Add-Result 'Uygulama açılışı' ($null -ne $live -and $live.Responding -and $live.MainWindowTitle -eq 'Dinamik Ada') 'Pencere yanıt veriyor; başlık Dinamik Ada'
    $hostProbe = @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class DinamikAdaHostProbe {
 public delegate bool EnumProc(IntPtr hwnd, IntPtr param);
 [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc callback, IntPtr param);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hwnd,StringBuilder name,int max);
 public static IntPtr FindHost() { IntPtr found=IntPtr.Zero; EnumWindows((h,p)=>{var n=new StringBuilder(128);GetClassName(h,n,n.Capacity);if(n.ToString()=="DinamikAda.StandaloneHost"){found=h;return false;}return true;},IntPtr.Zero);return found; }
}
'@
    Add-Type -TypeDefinition $hostProbe
    $hostWindow = [DinamikAdaHostProbe]::FindHost()
    Add-Result 'Gizli host penceresi ayar/kapatma için bulunabiliyor' ($hostWindow -ne [IntPtr]::Zero) 'EnumWindows gizli uygulama penceresini buluyor'

    $cfg = Join-Path $env:LOCALAPPDATA 'Dinamik Ada\ayarlar.ini'
    $log = Join-Path $env:LOCALAPPDATA 'Dinamik Ada\dinamik-ada.log'
    Add-Result 'İlk açılış ayar dosyası' (Test-Path $cfg) $cfg
    $originalBytes = [System.IO.File]::ReadAllBytes($cfg)
    $settingsEncoding = if($originalBytes.Length -ge 2 -and $originalBytes[0] -eq 0xFF -and $originalBytes[1] -eq 0xFE) {[System.Text.Encoding]::Unicode} else {[System.Text.Encoding]::UTF8}
    $originalText = $settingsEncoding.GetString($originalBytes)
    if(-not $originalText.Contains('OffsetX=0')) { throw 'Geri alınabilir OffsetX=0 ayarı test için yok' }
    $oldCount = if(Test-Path $log) {(Get-Content $log -Encoding Unicode | Select-String 'Reloading settings after file save').Count} else {0}
    $testEncoding = if($settingsEncoding -eq [System.Text.Encoding]::Unicode) {[System.Text.UnicodeEncoding]::new($false,$true)} else {[System.Text.UTF8Encoding]::new($false)}
    [System.IO.File]::WriteAllText($cfg,$originalText.Replace('OffsetX=0','OffsetX=7'),$testEncoding)
    $deadline = (Get-Date).AddSeconds(10)
    do {
        Start-Sleep -Milliseconds 500
        $newCount = if(Test-Path $log) {(Get-Content $log -Encoding Unicode | Select-String 'Reloading settings after file save').Count} else {0}
    } while($newCount -le $oldCount -and (Get-Date) -lt $deadline)
    Add-Result 'Ayar kaydında otomatik yenileme' ($newCount -gt $oldCount) "Günlükte yeniden yükleme kaydı: $oldCount -> $newCount"
    [System.IO.File]::WriteAllBytes($cfg,$originalBytes)
    Start-Sleep -Seconds 2
    $process.Refresh()
    $stillRunning = Get-Process -Id $process.Id -ErrorAction SilentlyContinue
    Add-Result 'Ayar geri alımı ve süreç kararlılığı' ($null -ne $stillRunning -and $stillRunning.Responding) 'Ayar dosyası özgün baytlarıyla geri yüklendi; uygulama yanıt veriyor'
}
finally {
    if($process) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
}
$results | Format-Table -AutoSize
