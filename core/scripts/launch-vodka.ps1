# Starts the game with the Kozmos Cekirdek build in this folder (version from VERSION.txt), keeping shared saves, settings, and mods.
param([switch]$Intro, [switch]$SeriesS, [switch]$SeriesX)
$ErrorActionPreference = 'Stop'
$vodkaDir = $PSScriptRoot
$vodkaVer = 'bilinmiyor'
$verFile = Join-Path $vodkaDir 'VERSION.txt'
if (Test-Path -LiteralPath $verFile -PathType Leaf) { $vodkaVer = (Get-Content -LiteralPath $verFile -TotalCount 1).Trim() }
$here = Split-Path -Parent $vodkaDir

$gameFile = Join-Path $here 'game-dir.txt'
if (-not (Test-Path -LiteralPath $gameFile)) { throw 'no game-dir.txt: run configure.cmd first' }
$gameDir = (Get-Content -LiteralPath $gameFile -TotalCount 1).Trim()
$title = Join-Path $gameDir 'game_scarlett_master.exe'
if (-not (Test-Path -LiteralPath $title)) { throw "no game at ${title}: run configure.cmd again" }

# options.ini: `key = value` lines, `;` starts a comment.
$ini = Join-Path $here 'options.ini'
$opt = @{ frame_rate = '60'; stream_budget = 'default' }
if (Test-Path -LiteralPath $ini) {
    foreach ($line in Get-Content -LiteralPath $ini) {
        $t = ($line -replace '[;#].*$', '').Trim()
        if (-not $t) { continue }
        $k, $v = $t -split '=', 2 | ForEach-Object { $_.Trim().ToLowerInvariant() }
        if ($null -eq $v -or -not $opt.ContainsKey($k)) { continue }
        $opt[$k] = $v
    }
}
if ($opt['frame_rate'] -notin '20', '30', '40', '60', '75', '90', '100', '110', '120') {
    throw "${ini}: frame_rate is 20..120, not $($opt['frame_rate'])"
}
if ($opt['stream_budget'] -notmatch '^(default|[1-9][0-9]{0,6})$') {
    throw "${ini}: stream_budget is default or a number of MB, not $($opt['stream_budget'])"
}

Get-ChildItem env:LARP_* | ForEach-Object { Remove-Item "env:$($_.Name)" }
$env:LARP_CACHE_DIR = Join-Path $here 'cache-vodka'
$env:LARP_DATA_DIR = Join-Path $here 'data'
$env:LARP_MODS_DIR = Join-Path $here 'mods'
$env:LARP_SHADER_REPLACE = Join-Path $vodkaDir 'shader-replace'
$env:LARP_MNK_BINDINGS = Join-Path $vodkaDir 'bindings.ini'
$settingsIni = Join-Path $env:LARP_DATA_DIR '7952987A\settings.ini'
$settingsText = if (Test-Path -LiteralPath $settingsIni -PathType Leaf) { Get-Content -LiteralPath $settingsIni -Raw } else { '' }
function Ensure-SettingIniKey([string]$key, [string]$val, [string]$section = 'picture') {
    if ($script:settingsText -match "(?m)^\s*$([regex]::Escape($key))\s*=") { return }
    $line = "$key = $val`r`n"
    if ($script:settingsText -match "(?im)^\s*\[$([regex]::Escape($section))\]\s*\r?\n") {
        $script:settingsText = [regex]::Replace($script:settingsText, "(?im)^(\s*\[$([regex]::Escape($section))\]\s*\r?\n)", "`$1$line", 1)
    } else {
        $script:settingsText = "[$section]`r`n$line`r`n$($script:settingsText)"
    }
    $script:settingsDirty = $true
}
$settingsDirty = $false
Ensure-SettingIniKey 'aim_vignette' 'off' 'picture'
Ensure-SettingIniKey 'dark_edges' 'off' 'picture'
Ensure-SettingIniKey 'menu_scale' '85%' 'picture'
Ensure-SettingIniKey 'overlay_opacity' '85%' 'picture'
Ensure-SettingIniKey 'rain_fix' 'on' 'picture'
Ensure-SettingIniKey 'ray_reconstruction' 'off' 'picture'
Ensure-SettingIniKey 'motion_blur' 'off' 'picture'
Ensure-SettingIniKey 'directional_screen_space_shadow_quality' '0' 'untested'
Ensure-SettingIniKey 'world_height_shadow_quality' '0' 'untested'
Ensure-SettingIniKey 'tree_tessellation_enabled' 'off' 'untested'
$effFrameRate = $opt['frame_rate']
if ($settingsText -match '(?m)^\s*frame_rate\s*=\s*(\d+)\b') {
    $effFrameRate = $Matches[1]
}
if ($effFrameRate -match '^\d+$' -and [int]$effFrameRate -gt 60) {
    # VODKA 0.8.1 requires LARP_FRAME_RATE env var to unlock frame_rate > 60
    $env:LARP_FRAME_RATE = $effFrameRate
} elseif ($settingsText -notmatch '(?m)^\s*frame_rate\s*=') {
    $env:LARP_FRAME_RATE = $effFrameRate
}
# Hardware detection (GPU vendor, VRAM, RAM, CPU threads) before setting engine paths
$isNvidia = $false
$isAmd = $false
$isRtx50 = $false
$vramGB = 0.0
$ramGB = 0.0
$cpuThreads = [Environment]::ProcessorCount
try {
    $gpus = Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue
    foreach ($g in $gpus) {
        $gn = [string]$g.Name
        if ($gn -match 'NVIDIA|GeForce|RTX|GTX|Quadro') { $isNvidia = $true }
        if ($gn -match 'RTX\s*50') { $isRtx50 = $true }
        if ($gn -match 'AMD|Radeon') { $isAmd = $true }
    }
    if ($isNvidia) { $isAmd = $false }
    $csSys = Get-CimInstance Win32_ComputerSystem -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($csSys -and $csSys.TotalPhysicalMemory) { $ramGB = [double]$csSys.TotalPhysicalMemory / 1GB }
    Get-ItemProperty 'HKLM:\SYSTEM\ControlSet001\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\0*' -Name 'HardwareInformation.qwMemorySize' -ErrorAction SilentlyContinue | ForEach-Object {
        $vRaw = $_.'HardwareInformation.qwMemorySize'
        if ($vRaw -is [byte[]]) { $vRaw = [BitConverter]::ToUInt64($vRaw, 0) }
        $gb = [double]$vRaw / 1GB
        if ($gb -gt $vramGB) { $vramGB = $gb }
    }
} catch {}

if (-not $isAmd) {
    # NVIDIA / genel: DLSS (Preset K) + Streamline + MFG-Unlocker + XeSS + FSR
    if ($isNvidia -and -not $env:LARP_DLSS_PRESET) { $env:LARP_DLSS_PRESET = 'K' }
    $dlssDir = Join-Path $vodkaDir 'dlss'
    $binDlssDir = Join-Path $here 'bin\dlss'
    if ((Test-Path -LiteralPath (Join-Path $dlssDir 'nvngx_dlss.dll') -PathType Leaf)) {
        $env:LARP_DLSS_PATH = $dlssDir
    } elseif ((Test-Path -LiteralPath (Join-Path $binDlssDir 'nvngx_dlss.dll') -PathType Leaf)) {
        $env:LARP_DLSS_PATH = $binDlssDir
    } else {
        $env:LARP_DLSS_PATH = $dlssDir
    }
    $slDir = Join-Path $vodkaDir 'streamline'
    $binSlDir = Join-Path $here 'bin\streamline'
    if ((Test-Path -LiteralPath (Join-Path $slDir 'sl.interposer.dll') -PathType Leaf)) {
        $env:LARP_STREAMLINE_DIR = $slDir
    } elseif ((Test-Path -LiteralPath (Join-Path $binSlDir 'sl.interposer.dll') -PathType Leaf)) {
        $env:LARP_STREAMLINE_DIR = $binSlDir
    } else {
        $env:LARP_STREAMLINE_DIR = $slDir
    }
    $mfgDll = Join-Path $vodkaDir 'mfg\MFGUnlocker.dll'
    $hasLegacyDxgi = (Test-Path -LiteralPath (Join-Path $vodkaDir 'dxgi.dll') -PathType Leaf) -or (Test-Path -LiteralPath (Join-Path $here 'dxgi.dll') -PathType Leaf)
    $int8Active = $env:LARP_DLSS_INT8 -and ($env:LARP_DLSS_INT8 -ne 'off')
    if ($isNvidia -and (Test-Path -LiteralPath $mfgDll -PathType Leaf) -and (-not $hasLegacyDxgi) -and (-not $int8Active) -and (-not $isRtx50)) {
        $mfgIni = Join-Path $vodkaDir 'RTX40MFG-UI.ini'
        try {
            if (-not (Test-Path -LiteralPath $mfgIni -PathType Leaf)) {
                [System.IO.File]::WriteAllText($mfgIni, "[Overlay]`r`nFirstLaunchMenuShown=1`r`nToggleKey=135`r`n", [System.Text.UTF8Encoding]::new($false))
            } else {
                $mfgTxt = [System.IO.File]::ReadAllText($mfgIni, [System.Text.UTF8Encoding]::new($false))
                $mfgNew = $mfgTxt
                if ($mfgNew -notmatch '(?m)^FirstLaunchMenuShown\s*=\s*1\s*$') {
                    if ($mfgNew -match '(?m)^FirstLaunchMenuShown\s*=') { $mfgNew = [regex]::Replace($mfgNew, '(?m)^FirstLaunchMenuShown\s*=.*', 'FirstLaunchMenuShown=1') }
                    elseif ($mfgNew -match '(?im)^\[Overlay\]') { $mfgNew = [regex]::Replace($mfgNew, '(?im)^(\[Overlay\]\s*\r?\n?)', "`$1FirstLaunchMenuShown=1`r`n") }
                    else { $mfgNew += "`r`n[Overlay]`r`nFirstLaunchMenuShown=1`r`n" }
                }
                if ($mfgNew -notmatch '(?m)^ToggleKey\s*=\s*135\s*$') {
                    if ($mfgNew -match '(?m)^ToggleKey\s*=') { $mfgNew = [regex]::Replace($mfgNew, '(?m)^ToggleKey\s*=.*', 'ToggleKey=135') }
                    elseif ($mfgNew -match '(?im)^\[Overlay\]') { $mfgNew = [regex]::Replace($mfgNew, '(?im)^(\[Overlay\]\s*\r?\n?)', "`$1ToggleKey=135`r`n") }
                    else { $mfgNew += "`r`n[Overlay]`r`nToggleKey=135`r`n" }
                }
                if ($mfgNew -ne $mfgTxt) { [System.IO.File]::WriteAllText($mfgIni, $mfgNew, [System.Text.UTF8Encoding]::new($false)) }
            }
            $mfgRtIni = Join-Path $vodkaDir 'RTXMFG-UI.ini'
            if (-not (Test-Path -LiteralPath $mfgRtIni -PathType Leaf)) {
                [System.IO.File]::WriteAllText($mfgRtIni, "[RTXMFG]`r`nFollowGameMode=1`r`n", [System.Text.UTF8Encoding]::new($false))
            } else {
                $rtTxt = [System.IO.File]::ReadAllText($mfgRtIni, [System.Text.UTF8Encoding]::new($false))
                if ($rtTxt -notmatch '(?m)^FollowGameMode\s*=\s*1\s*$') {
                    $rtNew = if ($rtTxt -match '(?m)^FollowGameMode\s*=') { [regex]::Replace($rtTxt, '(?m)^FollowGameMode\s*=.*', 'FollowGameMode=1') } else { $rtTxt + "`r`n[RTXMFG]`r`nFollowGameMode=1`r`n" }
                    [System.IO.File]::WriteAllText($mfgRtIni, $rtNew, [System.Text.UTF8Encoding]::new($false))
                }
            }
            $mfgJson = Join-Path $vodkaDir 'RTXMFG-Universal.json'
            if (Test-Path -LiteralPath $mfgJson -PathType Leaf) {
                $mj = [System.IO.File]::ReadAllText($mfgJson, [System.Text.UTF8Encoding]::new($false))
                if ($mj -match '"followGame"\s*:\s*false' -or $mj -match '"mode"\s*:\s*"fixed"') {
                    [System.IO.File]::WriteAllText($mfgJson, '{"followGame":true,"mode":"game","multiplier":0,"dynamicTargetFrameRate":0,"dlssgPreset":0,"dlssgDefaults":1,"vsyncMode":0,"reflexFrameLimitFps":0,"generatedOnlyDebug":false,"intervalLogging":false,"version":13}', [System.Text.UTF8Encoding]::new($false))
                }
            }
        } catch {}
        $env:LARP_MFG_UNLOCKER = $mfgDll
    }
} else {
    # AMD Radeon: NVIDIA yollari kesinlikle kapali ve gizli kalir
    Remove-Item Env:LARP_DLSS_PATH, Env:LARP_STREAMLINE_DIR, Env:LARP_MFG_UNLOCKER, Env:LARP_REFLEX, Env:LARP_DLSS_PRESET, Env:LARP_DLSS_INT8 -ErrorAction SilentlyContinue
}
# FSR: guncel vodka\fsr once, yoksa eski bin\fsr
foreach ($fsrDir in @((Join-Path $vodkaDir 'fsr'), (Join-Path $here 'bin\fsr'))) {
    if (Test-Path -LiteralPath (Join-Path $fsrDir 'amd_fidelityfx_loader_dx12.dll') -PathType Leaf) { $env:LARP_FSR_PATH = $fsrDir; break }
}
# XeSS (AMD / Intel / NVIDIA): vodka\xess once, yoksa bin\xess
foreach ($xessDir in @((Join-Path $vodkaDir 'xess'), (Join-Path $here 'bin\xess'))) {
    if (Test-Path -LiteralPath (Join-Path $xessDir 'libxess.dll') -PathType Leaf) { $env:LARP_XESS_PATH = $xessDir; break }
}
$env:LARP_DS_TRIGGERS = '1'
$env:LARP_PROMPTS = 'keys'
$env:LARP_TRAINER = '1'

$logs = Join-Path $here 'logs'
New-Item -ItemType Directory -Force $env:LARP_CACHE_DIR, $env:LARP_DATA_DIR, $logs | Out-Null
$log = Join-Path $logs 'play.log'
Set-Location -LiteralPath $here

$userEnv = Join-Path $here 'user.env'
if (Test-Path -LiteralPath $userEnv -PathType Leaf) {
    Write-Host "user.env: $userEnv"
    try {
        foreach ($userLine in Get-Content -LiteralPath $userEnv) {
            $userText = $userLine.Trim()
            if (-not $userText -or $userText -match '^[#;]') { continue }
            if ($userText -notmatch '^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*)$') { continue }
            $userName = $Matches[1]
            $userValue = $Matches[2]
            if ($userValue -match '^"(.*)"$' -or $userValue -match "^'(.*)'$") { $userValue = $Matches[1] }
            if ($userValue) { Set-Item -LiteralPath "env:$userName" -Value $userValue }
            elseif (Test-Path -LiteralPath "env:$userName") { Remove-Item -LiteralPath "env:$userName" }
        }
    } catch {
        Write-Warning "user.env: $($_.Exception.Message) The game starts all the same."
    }
}
$userPs1 = Join-Path $here 'user.ps1'
if (Test-Path -LiteralPath $userPs1 -PathType Leaf) {
    Write-Host "user.ps1: $userPs1"
    try {
        . $userPs1
    } catch {
        Write-Warning "user.ps1, line $($_.InvocationInfo.ScriptLineNumber): $($_.Exception.Message) The game starts all the same."
    }
    $ErrorActionPreference = 'Stop'
    Set-Location -LiteralPath $here
}

# Kozmos launcher AYARLAR (kozmos\kozmos.ini): user.ps1'den sonra uygulanir ve onu ezer.
$kzIni = Join-Path $here 'kozmos\kozmos.ini'
$kzProfil = 'varsayilan'
$kzPerfSet = @()
if (Test-Path -LiteralPath $kzIni -PathType Leaf) {
    try {
        $kzCfg = @{}
        foreach ($kzLine in Get-Content -LiteralPath $kzIni) {
            $kzT = ($kzLine -replace '[;#].*$', '').Trim()
            if (-not $kzT -or $kzT.StartsWith('[')) { continue }
            $kzKv = $kzT -split '=', 2
            if ($kzKv.Count -eq 2) { $kzCfg[$kzKv[0].Trim().ToLowerInvariant()] = $kzKv[1].Trim().ToLowerInvariant() }
        }
        if ($kzCfg['cozunurluk'] -match '^\d{3,5}x\d{3,5}$') { $env:LARP_RESOLUTION = $kzCfg['cozunurluk'] }
        elseif (-not $env:LARP_RESOLUTION) { $env:LARP_RESOLUTION = '2560x1440' }
        if ($kzCfg['ekran'] -eq 'borderless' -or $kzCfg['ekran'] -eq 'windowed') { Ensure-SettingIniKey 'display_mode' $kzCfg['ekran'] 'picture' }
        # Yalnızca ayar settings.ini içinde yoksa ilk varsayılanı yaz (F10'da "Ortam" kilidi oluşmasın)
        foreach ($kzFx in @(@('alan_derinligi', 'depth_of_field'), @('isi_pusu', 'heat_haze'), @('vinyet', 'vignette'))) {
            $kzV = $kzCfg[$kzFx[0]]
            if ($kzV -eq '0') { Ensure-SettingIniKey $kzFx[1] 'off' 'picture' }
            elseif ($kzV -eq '1') { Ensure-SettingIniKey $kzFx[1] 'on' 'picture' }
        }
        if ($settingsDirty -and (Test-Path -LiteralPath (Split-Path -Parent $settingsIni) -PathType Container)) {
            [System.IO.File]::WriteAllText($settingsIni, $settingsText, [System.Text.UTF8Encoding]::new($false))
            $settingsDirty = $false
        }
        $kzDil = $kzCfg['dil']
        # Kozmos Cekirdek: F10 menusunun dili
        if ($kzDil) { $env:KOZMOS_DIL = $kzDil }
        if (-not $env:LARP_OVERLAY_THEME) { $env:LARP_OVERLAY_THEME = 'obsidian;bg=#0b0c0f;bg-elevated=#13151a;surface=#191c23;surface-hover=#222631;border=#232731;border-strong=#353b4a;fg=#f2f4f8;fg-muted=#98a0ae;fg-subtle=#626a78;accent=#dfaa62;accent-fg=#0b0c0f;ok=#4ac986;warn=#dfaa62;danger=#e05662' }
        # Kozmos Ayarlar menusunun tusu (cekirdek; verilmezse F10)
        if ($kzCfg['ayar_tusu'] -match '^f([1-9]|1[0-2])$') { $env:KOZMOS_AYAR_TUSU = $kzCfg['ayar_tusu'] } else { $env:KOZMOS_AYAR_TUSU = 'f10' }
        # Kozmos performans denemeleri (kozmos.ini [performans]): yalniz izin verilen cekirdek ayarlari.
        # Bos ya da 'varsayilan' olan ayar cekirdegin kendi secimine birakilir.
        foreach ($kzK in @('larp_thin_threads', 'larp_subrender_workers', 'larp_pipeline_workers', 'larp_in_world_pipeline_workers',
                           'larp_dstorage_workers', 'larp_host_ram_floor_mb', 'larp_dstorage_zlib_cap_mb', 'larp_defer_lists',
                           'larp_amd_glass_prepass', 'larp_alias_share', 'larp_kills_go_on', 'larp_xess_fg',
                           'larp_thin_priority', 'larp_title_priority_max', 'larp_cores', 'larp_thin_cores',
                           'larp_priority_boost', 'larp_audio_priority', 'larp_preload_threads', 'larp_texevent_threads',
                           'larp_frame_generation', 'larp_frame_generator', 'larp_reflex',
                           'kozmos_olcum', 'kozmos_olcum_sn')) {
            $kzV = $kzCfg[$kzK]
            if ($kzV -and $kzV -ne 'varsayilan' -and $kzV -match '^[a-z0-9_.-]{1,16}$') {
                Set-Item -LiteralPath "env:$($kzK.ToUpperInvariant())" -Value $kzV
                $kzPerfSet += "$($kzK.ToUpperInvariant())=$kzV"
            }
        }
        if ($kzCfg['performans_profili'] -match '^[a-z0-9_-]{1,24}$') { $kzProfil = $kzCfg['performans_profili'] }
        $kzAlt = $kzCfg['altyazi']
        $kzDub = $kzCfg['dublaj']
        $trIni = Join-Path $vodkaDir 'tr_yama\tr_yama.ini'
        if ((Test-Path -LiteralPath $trIni -PathType Leaf) -and ($kzAlt -or $kzDil)) {
            $wantSub = ($kzAlt -eq 'tr') -or ((-not $kzAlt -or $kzAlt -eq 'auto') -and $kzDil -eq 'tr-tr')
            $subVal = if ($wantSub) { '1' } else { '0' }
            $trTxt = [System.IO.File]::ReadAllText($trIni, [System.Text.Encoding]::UTF8)
            if ($trTxt -match '(?m)^enabled\s*=\s*\d+') {
                $newTr = [regex]::Replace($trTxt, '(?m)^enabled\s*=\s*\d+', "enabled = $subVal")
                if ($newTr -ne $trTxt) { [System.IO.File]::WriteAllText($trIni, $newTr, [System.Text.UTF8Encoding]::new($false)) }
            }
        }
        $wantDub = ($kzDub -eq 'tr') -or ((-not $kzDub -or $kzDub -eq 'auto') -and $kzDil -eq 'tr-tr')
        $rpfOn = Join-Path $here 'mods\KozmosRpfMods.dll'
        $rpfOff = Join-Path $here 'mods\KozmosRpfMods.dll.off'
        if ((-not $wantDub) -and (Test-Path -LiteralPath $rpfOn -PathType Leaf)) {
            Move-Item -LiteralPath $rpfOn -Destination $rpfOff -Force
        } elseif ($wantDub -and (Test-Path -LiteralPath $rpfOff -PathType Leaf) -and -not (Test-Path -LiteralPath $rpfOn -PathType Leaf)) {
            Move-Item -LiteralPath $rpfOff -Destination $rpfOn -Force
        }
    } catch {
        Write-Warning "kozmos.ini: $($_.Exception.Message) The game starts all the same."
    }
}

# KozmosUpdater: yalnizca eski (Kozmos Cekirdek olmayan) kurulumlarda Turkce yamayi uygular.
# Kozmos Cekirdek'te Turkce yerlesiktir ve cekirdek Kozmos paketiyle guncellenir; exe'ye dokunulmaz.
$kzUpd = Join-Path $here 'kozmos\KozmosUpdater.exe'
$kzCore = Test-Path -LiteralPath (Join-Path $vodkaDir 'kozmos-cekirdek.txt') -PathType Leaf
if ((-not $kzCore) -and (Test-Path -LiteralPath $kzUpd -PathType Leaf)) {
    try {
        $kzArgs = @('--quiet', '--base', "`"$here`"")
        $kzP = Start-Process -FilePath $kzUpd -ArgumentList (@('patch-tr') + $kzArgs) -WindowStyle Hidden -PassThru -Wait
        if ($kzP.ExitCode -ne 0) { Write-Warning "KozmosUpdater patch-tr kod $($kzP.ExitCode): kozmos\logs\updater.log" }
        Start-Process -FilePath $kzUpd -ArgumentList (@('check') + $kzArgs) -WindowStyle Hidden | Out-Null
    } catch {
        Write-Warning "KozmosUpdater: $($_.Exception.Message) The game starts all the same."
    }
}

# Ensure VehicleAutoCenter stays off and DpadUp doesn't clash with Police Mod (T) in vodka\bindings.ini
$vodkaBind = Join-Path $vodkaDir 'bindings.ini'
if (Test-Path -LiteralPath $vodkaBind -PathType Leaf) {
    $vb = [System.IO.File]::ReadAllText($vodkaBind, [System.Text.Encoding]::UTF8)
    $vbNew = $vb
    if ($vbNew -match '(?m)^VehicleAutoCenter\s*=\s*(?!off\b).*$') {
        $vbNew = [regex]::Replace($vbNew, '(?m)^VehicleAutoCenter\s*=.*$', 'VehicleAutoCenter = off')
    }
    if ($vbNew -match '(?m)^DpadUp\s*=\s*Up,\s*T\s*$') {
        $vbNew = [regex]::Replace($vbNew, '(?m)^DpadUp\s*=\s*Up,\s*T\s*$', 'DpadUp = Up')
    }
    if ($vbNew -ne $vb) {
        [System.IO.File]::WriteAllText($vodkaBind, $vbNew, [System.Text.UTF8Encoding]::new($false))
    }
}

# Kozmos Menu: prevent startup first-person lock and ensure V keybind is present
$kmSettings = Join-Path $here 'mods\KozmosMenu\settings.ini'
if (Test-Path -LiteralPath $kmSettings -PathType Leaf) {
    try {
        $kmRaw = [System.IO.File]::ReadAllText($kmSettings, [System.Text.Encoding]::UTF8)
        $kmNew = [regex]::Replace($kmRaw, '(?im)^[ \t]*remember\.player\.First Person\s*=.*\r?\n?', '')
        if ($kmNew -notmatch '(?im)^\s*first_person_key\s*=') {
            if ($kmNew.Length -gt 0 -and -not $kmNew.EndsWith("`n")) { $kmNew += "`r`n" }
            $kmNew += "first_person_key=V`r`n"
        }
        if ($kmNew -ne $kmRaw) {
            [System.IO.File]::WriteAllText($kmSettings, $kmNew, [System.Text.UTF8Encoding]::new($false))
        }
    } catch {}
}

# Sync staged Police Mod from kozmos\tools\polis if present and guard [RadioActions] against W/A binding
$polisStage = Join-Path $here 'kozmos\tools\polis'
if (Test-Path -LiteralPath $polisStage -PathType Container) {
    try {
        $modsDir = Join-Path $here 'mods'
        if (-not (Test-Path -LiteralPath $modsDir -PathType Container)) { New-Item -ItemType Directory -Path $modsDir -Force | Out-Null }
        $srcDll = Join-Path $polisStage 'Florinida FR.dll'
        if (Test-Path -LiteralPath $srcDll -PathType Leaf) {
            $dstOn = Join-Path $modsDir 'Florinida FR.dll'
            $dstOff = Join-Path $modsDir 'Florinida FR.dll.off'
            $dstDll = if ((-not (Test-Path -LiteralPath $dstOn -PathType Leaf)) -and (Test-Path -LiteralPath $dstOff -PathType Leaf)) { $dstOff } else { $dstOn }
            $si = Get-Item -LiteralPath $srcDll
            $need = -not (Test-Path -LiteralPath $dstDll -PathType Leaf)
            if (-not $need) {
                $di = Get-Item -LiteralPath $dstDll
                if ($di.Length -ne $si.Length -or $si.LastWriteTimeUtc -gt $di.LastWriteTimeUtc) { $need = $true }
            }
            if ($need) { Copy-Item -LiteralPath $srcDll -Destination $dstDll -Force -ErrorAction SilentlyContinue }
        }
        foreach ($fn in @('FlorinidaHud.renderer', 'VIbrantFR.asi', 'Florinida FR-station.ini', 'Florinida FR-streets.ini')) {
            $s = Join-Path $polisStage $fn
            $d = Join-Path $modsDir $fn
            if (Test-Path -LiteralPath $s -PathType Leaf) {
                $si = Get-Item -LiteralPath $s
                $need = -not (Test-Path -LiteralPath $d -PathType Leaf)
                if (-not $need) {
                    $di = Get-Item -LiteralPath $d
                    if ($di.Length -ne $si.Length -or $si.LastWriteTimeUtc -gt $di.LastWriteTimeUtc) { $need = $true }
                }
                if ($need) { Copy-Item -LiteralPath $s -Destination $d -Force -ErrorAction SilentlyContinue }
            }
        }
        $sIni = Join-Path $polisStage 'Florinida FR.ini'
        $dIni = Join-Path $modsDir 'Florinida FR.ini'
        if ((Test-Path -LiteralPath $sIni -PathType Leaf) -and (-not (Test-Path -LiteralPath $dIni -PathType Leaf))) {
            Copy-Item -LiteralPath $sIni -Destination $dIni -ErrorAction SilentlyContinue
        }
    } catch {}
}
$polisIni = Join-Path $here 'mods\Florinida FR.ini'
if (Test-Path -LiteralPath $polisIni -PathType Leaf) {
    try {
        $piRaw = [System.IO.File]::ReadAllText($polisIni, [System.Text.Encoding]::UTF8)
        $raIdx = $piRaw.IndexOf('[RadioActions]', [System.StringComparison]::OrdinalIgnoreCase)
        if ($raIdx -ge 0) {
            $head = $piRaw.Substring(0, $raIdx)
            $tail = $piRaw.Substring($raIdx)
            $tailNew = [regex]::Replace($tail, '(?m)^(?:65|87)=.*\r?\n?', '')
            if ($tailNew -ne $tail) {
                [System.IO.File]::WriteAllText($polisIni, $head + $tailNew, [System.Text.UTF8Encoding]::new($false))
            }
        }
    } catch {}
}

# Kozmos: en zayif halka darbogaz korumasi + AMD/NVIDIA ayri motor yollari (v1.0.4)
$amdMarkSafeOnExit = $false
$amdSafeFlag = Join-Path $here 'kozmos\state\amd-ilk-acilis.ok'
try {
    $isTinyVram = ($vramGB -gt 0 -and $vramGB -lt 6.8)
    $isLowVram  = ($vramGB -gt 0 -and $vramGB -le 8.6)
    $isLowRam   = ($ramGB -gt 0 -and $ramGB -le 17.0)
    $isMidRam   = ($ramGB -gt 17.0 -and $ramGB -lt 28.0)
    if ($opt['stream_budget'] -eq 'default') {
        if ($vramGB -gt 0 -and $vramGB -le 6.5) { $opt['stream_budget'] = '3000' }
        elseif ($vramGB -gt 0 -and $vramGB -le 8.6) { $opt['stream_budget'] = if ($isLowRam) { '3600' } else { '4200' } }
        elseif ($vramGB -gt 0 -and $vramGB -le 10.6) { $opt['stream_budget'] = if ($isLowRam) { '4400' } else { '5000' } }
        elseif ($vramGB -gt 0 -and $vramGB -le 12.6) { $opt['stream_budget'] = if ($isLowRam) { '4800' } else { '5600' } }
        elseif ($isLowRam) { $opt['stream_budget'] = '5200' }
    }
    # Tum sistemler icin hizli surus yol/doku "patates olma" korumasi (VODKA 0.8.1 VRAM/RAM baskisinda otomatik geri cekilir)
    if (-not $env:LARP_DSTORAGE_PRIORITY) { $env:LARP_DSTORAGE_PRIORITY = 'match' }
    if (-not $env:LARP_ADAPTIVE_MIP_LIMITS) { $env:LARP_ADAPTIVE_MIP_LIMITS = '1' }
    if ($cpuThreads -ge 12 -and -not $env:LARP_DSTORAGE_WORKERS) { $env:LARP_DSTORAGE_WORKERS = '4' }
    # Streamline DLSS-G / FG aktifken LARP_VSYNC=1'in 101ms flipMetering kilitlenmesini engelle
    if ($settingsText -match '(?m)^\s*frame_generation\s*=\s*(?:2x|3x|4x|5x|6x)\b') {
        Remove-Item Env:LARP_VSYNC -ErrorAction SilentlyContinue
    }
    if ($vramGB -gt 0 -and $vramGB -le 10.6) {
        Remove-Item Env:LARP_KEPT_MIPS_MB -ErrorAction SilentlyContinue
    }
    # RAM katmani: dusuk RAM'de sanal bellek baskisini dusur, orta/yuksek RAM'de akis onbellegini koru
    $freeRamGB = 0.0
    try {
        $osMem = Get-CimInstance Win32_OperatingSystem -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($osMem -and $osMem.FreePhysicalMemory) { $freeRamGB = [double]$osMem.FreePhysicalMemory / 1MB }
    } catch {}
    if ($isLowRam) {
        if (-not $env:LARP_HOST_RAM_FLOOR_MB) { $env:LARP_HOST_RAM_FLOOR_MB = '768' }
        if (-not $env:LARP_DSTORAGE_ZLIB_CAP_MB) { $env:LARP_DSTORAGE_ZLIB_CAP_MB = '3072' }
        if (-not $env:LARP_INFLATE_CACHE_MB) { $env:LARP_INFLATE_CACHE_MB = '192' }
        if (-not $env:LARP_UPLOAD_HEAP_RETAIN) { $env:LARP_UPLOAD_HEAP_RETAIN = '0' }
    } elseif ($isMidRam) {
        if (-not $env:LARP_HOST_RAM_FLOOR_MB) { $env:LARP_HOST_RAM_FLOOR_MB = '640' }
        if (-not $env:LARP_DSTORAGE_ZLIB_CAP_MB) { $env:LARP_DSTORAGE_ZLIB_CAP_MB = '4096' }
        if (-not $env:LARP_INFLATE_CACHE_MB) { $env:LARP_INFLATE_CACHE_MB = '512' }
    } else {
        if (-not $env:LARP_HOST_RAM_FLOOR_MB) { $env:LARP_HOST_RAM_FLOOR_MB = '512' }
        if (-not $env:LARP_DSTORAGE_ZLIB_CAP_MB) { $env:LARP_DSTORAGE_ZLIB_CAP_MB = '6144' }
        if (-not $env:LARP_INFLATE_CACHE_MB) { $env:LARP_INFLATE_CACHE_MB = '1024' }
    }
    # CPU cekirdek/is parcacigi katmani: VODKA 0.8.1 varsayilan deferred-list ve dinamik LPT zamanlayicisi korunur
    # (eski LARP_DEFER_LISTS=0, LARP_SUBRENDER_WORKERS=4 ve LARP_THIN_STREAM_YIELD=1 hizli suruste yavaslatiyordu)
    if ($cpuThreads -le 8) {
        if (-not $env:LARP_IN_WORLD_PIPELINE_WORKERS) { $env:LARP_IN_WORLD_PIPELINE_WORKERS = '2' }
        if (-not $env:LARP_THIN_LARGEST_FIRST) { $env:LARP_THIN_LARGEST_FIRST = '1' }
    } elseif ($cpuThreads -le 12) {
        if (-not $env:LARP_IN_WORLD_PIPELINE_WORKERS) { $env:LARP_IN_WORLD_PIPELINE_WORKERS = '3' }
        if (-not $env:LARP_THIN_LARGEST_FIRST) { $env:LARP_THIN_LARGEST_FIRST = '1' }
    }
    if ($isAmd) {
        Remove-Item Env:LARP_DLSS_PATH, Env:LARP_STREAMLINE_DIR, Env:LARP_MFG_UNLOCKER, Env:LARP_REFLEX, Env:LARP_DLSS_PRESET, Env:LARP_DLSS_INT8 -ErrorAction SilentlyContinue
        # RX 6000 / RX 9000 / bilinmeyen RDNA kartlarda cam shader takilmasi/titremesini engelle (RX 7000 kullanici ayarina birakilir)
        $isRx7000 = $false
        try {
            foreach ($g in (Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue)) {
                if ([string]$g.Name -match 'RX\s*7\d{3}') { $isRx7000 = $true }
            }
        } catch {}
        $amdGlass = if ($kzCfg -and $kzCfg['amd_glass_prepass'] -eq '1') { '1' } elseif ($isRx7000 -and -not ($kzCfg -and $kzCfg['amd_glass_prepass'] -eq '0')) { '1' } else { '0' }
        if (-not $env:LARP_AMD_GLASS_PREPASS) { $env:LARP_AMD_GLASS_PREPASS = $amdGlass }
        $amdAlias = if ($kzCfg -and $kzCfg['amd_alias_share']) { $kzCfg['amd_alias_share'] } else { 'auto' }
        if (($amdAlias -eq '1') -or ($amdAlias -eq 'auto' -and $vramGB -gt 0 -and $vramGB -le 12.8)) {
            if (-not $env:LARP_ALIAS_SHARE) { $env:LARP_ALIAS_SHARE = '1' }
        }
        $amdRdna = if ($kzCfg -and $kzCfg['amd_kills_go_on']) { $kzCfg['amd_kills_go_on'] } else { 'rdna-exclusions' }
        if ($amdRdna -ne 'default' -and -not $env:LARP_KILLS_GO_ON) { $env:LARP_KILLS_GO_ON = $amdRdna }

        $amdSafeEnabled = (-not $kzCfg) -or ($kzCfg['amd_guvenli_baslangic'] -ne '0')
        if ($amdSafeEnabled -and -not (Test-Path -LiteralPath $amdSafeFlag -PathType Leaf)) {
            $env:LARP_UPSCALER = 'default'
            $env:LARP_FRAME_GENERATION = 'off'
            $env:LARP_FRAME_GENERATOR = 'off'
            $amdMarkSafeOnExit = $true
        } elseif ($settingsText -match '(?m)^\s*frame_generation\s*=\s*2x\b') {
            $wantXessFg = ($settingsText -notmatch '(?m)^\s*frame_generator\s*=\s*fsr\b')
            if ($wantXessFg -and $env:LARP_XESS_PATH -and (Test-Path -LiteralPath (Join-Path $env:LARP_XESS_PATH 'libxess_fg.dll') -PathType Leaf)) {
                $env:LARP_XESS_FG = '2'
            }
        }
    }
} catch {}

$console = if ($SeriesS) { 'series-s' } else { 'series-x' }
# Otomatik konsol bellek havuzu iyilestirme: eski kozmos.ini kaynakli series-s yuzunden 8.8+ GB VRAM / 18+ GB RAM sistemlerde harita patates olmasin
try {
    $forceConsole = ($kzCfg -and $kzCfg['konsol_zorla'] -eq '1')
    if (-not $forceConsole) {
        if ($vramGB -gt 0 -and $vramGB -lt 6.8) {
            $console = 'series-s'
        } elseif ($console -eq 'series-s' -and $vramGB -ge 8.8 -and $ramGB -ge 18.0) {
            $console = 'series-x'
            if (Test-Path -LiteralPath $kzIni -PathType Leaf) {
                $kzRawFix = [System.IO.File]::ReadAllText($kzIni, [System.Text.Encoding]::UTF8)
                $kzNewFix = [regex]::Replace($kzRawFix, '(?m)^konsol\s*=\s*series-s\s*$', 'konsol=series-x')
                if ($kzNewFix -ne $kzRawFix) {
                    [System.IO.File]::WriteAllText($kzIni, $kzNewFix, [System.Text.UTF8Encoding]::new($false))
                }
            }
        }
    }
    # settings.ini akis korumasi: series-x'te vehicle_hd_count=2 kalmis ise yukselt; lod_scale/grass_lod=1.5'i 1'e cek
    if (Test-Path -LiteralPath $settingsIni -PathType Leaf) {
        $stRaw = [System.IO.File]::ReadAllText($settingsIni, [System.Text.Encoding]::UTF8)
        $stNew = $stRaw
        if ($console -eq 'series-x' -and $vramGB -ge 8.8) {
            $targetHd = if ($vramGB -ge 10.0) { '8' } else { '6' }
            $stNew = [regex]::Replace($stNew, '(?m)^vehicle_hd_count\s*=\s*2\s*$', "vehicle_hd_count = $targetHd")
        }
        if ($cpuThreads -le 12 -or ($vramGB -gt 0 -and $vramGB -le 12.6)) {
            $stNew = [regex]::Replace($stNew, '(?m)^lod_scale\s*=\s*1\.5\s*$', 'lod_scale = 1')
            $stNew = [regex]::Replace($stNew, '(?m)^grass_lod\s*=\s*1\.5\s*$', 'grass_lod = 1')
        }
        if ($stNew -ne $stRaw) {
            [System.IO.File]::WriteAllText($settingsIni, $stNew, [System.Text.UTF8Encoding]::new($false))
        }
    }
} catch {}
$args_ = @('run', "`"$title`"", '--execute', '--console', $console)
if ($opt['stream_budget'] -ne 'default') { $args_ += @('--stream-budget', $opt['stream_budget']) }
# Kozmos: shader hazirligi (kozmos.ini [motor] shader_hazirlik = full / balanced / fast). Pipeline'lar oyun
# baslamadan hazirlanir, oyun icinde derleme takilmasi olmaz. Cekirdek bu secenegi tanimiyorsa hic eklenmez.
$kzPrep = 'full'
if ($kzCfg -and $kzCfg['shader_hazirlik'] -match '^(full|balanced|fast)$') { $kzPrep = $kzCfg['shader_hazirlik'] }
try {
    $kzHelp = (& (Join-Path $vodkaDir 'vodka.exe') run --help 2>&1 | Out-String)
    if ($kzHelp -match '--prepare-mode') { $args_ += @('--prepare-mode', $kzPrep) }
} catch {
    Write-Warning "shader_hazirlik: $($_.Exception.Message) The game starts all the same."
}
$ErrorActionPreference = 'Stop'
$args_ += '--'
if (-not $Intro) { $args_ += '-skipToIIS' }

$logRes = if ($env:LARP_RESOLUTION) { $env:LARP_RESOLUTION } else { 'default' }
Write-Host "Kozmos Cekirdek v$vodkaVer | game: $title, console: $console, res: $logRes"
Write-Host "cache: $($env:LARP_CACHE_DIR) | mods: $($env:LARP_MODS_DIR)"
Write-Host "log:  $log"
Write-Host "performans profili: $kzProfil $($kzPerfSet -join ' ')"
$p = Start-Process -FilePath (Join-Path $vodkaDir 'vodka.exe') -ArgumentList $args_ -NoNewWindow -PassThru `
    -RedirectStandardOutput $log -RedirectStandardError "$log.err"
$null = $p.Handle
$p.WaitForExit()
if (Test-Path -LiteralPath "$log.err") {
    Get-Content -LiteralPath "$log.err" | Add-Content -LiteralPath $log
    Remove-Item -LiteralPath "$log.err"
}
# Kozmos olcum: her oyunun kaydini kozmos\olcum klasorune sakla (son 30), karsilastirma icin.
try {
    $kzOlc = Join-Path $here 'kozmos\olcum'
    New-Item -ItemType Directory -Path $kzOlc -Force | Out-Null
    $kzStamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    Copy-Item -LiteralPath $log -Destination (Join-Path $kzOlc "${kzStamp}_${kzProfil}.log") -Force
    Add-Content -LiteralPath (Join-Path $kzOlc 'index.txt') -Value "$kzStamp | profil=$kzProfil | cekirdek=$vodkaVer | cikis=$($p.ExitCode) | $($kzPerfSet -join ' ')" -Encoding ASCII
    Get-ChildItem -LiteralPath $kzOlc -Filter '*.log' | Sort-Object LastWriteTime -Descending | Select-Object -Skip 30 | Remove-Item -Force
} catch {
    Write-Warning "kozmos olcum: $($_.Exception.Message)"
}
if ($amdMarkSafeOnExit -and $p.ExitCode -eq 0) {
    try {
        New-Item -ItemType Directory -Path (Split-Path -Parent $amdSafeFlag) -Force | Out-Null
        [System.IO.File]::WriteAllText($amdSafeFlag, "ok`r`n", [System.Text.UTF8Encoding]::new($false))
    } catch {}
}
Write-Host "exit $($p.ExitCode)"
exit $p.ExitCode