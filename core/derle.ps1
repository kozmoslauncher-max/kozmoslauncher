# Kozmos Cekirdek derleme betigi (VODKA v0.7.5 tabanli, GPL-3.0-or-later)
# Cift tikla: KozmosCekirdek-Derle.bat. Ilk seferde Rust'i kurar (~1 GB), sonra derler (10-40 dk).
# Cikti: cikti\vodka.exe ve cikti\vodka.exe.sha256.txt. Hicbir oyun / Kozmos dosyasina yazmaz.
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$out = Join-Path $here 'cikti'
New-Item -ItemType Directory -Force $out | Out-Null
$log = Join-Path $out 'derleme.log'
Start-Transcript -LiteralPath $log -Force | Out-Null
$ok = $false
try {
    $src = Join-Path $here 'kaynak'
    $zip = Get-ChildItem -LiteralPath $here -Filter 'KozmosCekirdek-*-kaynak.zip' | Sort-Object Name -Descending | Select-Object -First 1
    if (-not $zip) { throw 'KozmosCekirdek-...-kaynak.zip bulunamadi.' }
    $stamp = Join-Path $src '.kaynak-zip.txt'
    $need = -not (Test-Path -LiteralPath (Join-Path $src 'Cargo.toml'))
    if (-not $need -and (Test-Path -LiteralPath $stamp)) { $need = ((Get-Content -LiteralPath $stamp -Raw).Trim() -ne $zip.Name) }
    if ($need) {
        Write-Host "Kaynak aciliyor: $($zip.Name)"
        if (Test-Path -LiteralPath $src) { Remove-Item -LiteralPath $src -Recurse -Force }
        Expand-Archive -LiteralPath $zip.FullName -DestinationPath $here -Force
        Set-Content -LiteralPath $stamp -Value $zip.Name -Encoding ASCII
    }

    # Rust (rustup) - yoksa kullanici klasorune kurulur
    $cargoBin = Join-Path $env:USERPROFILE '.cargo\bin'
    if (-not (Test-Path -LiteralPath (Join-Path $cargoBin 'rustup.exe'))) {
        Write-Host 'Rust kuruluyor (rustup)...'
        $init = Join-Path $env:TEMP 'rustup-init.exe'
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -Uri 'https://win.rustup.rs/x86_64' -OutFile $init -UseBasicParsing
        & $init -y --default-toolchain none --profile minimal
        if ($LASTEXITCODE -ne 0) { throw "Rust kurulamadi (kod $LASTEXITCODE)." }
    }
    $env:Path = "$cargoBin;$env:Path"
    Set-Location -LiteralPath $src
    $tc = (Select-String -LiteralPath (Join-Path $src 'rust-toolchain.toml') -Pattern 'channel\s*=\s*"([^"]+)"').Matches[0].Groups[1].Value
    Write-Host "Rust $tc hazirlaniyor..."
    & rustup toolchain install $tc --profile minimal --target x86_64-pc-windows-msvc
    if ($LASTEXITCODE -ne 0) { throw "Rust $tc kurulamadi." }

    # DXC (Windows SDK ya da Vulkan SDK)
    $dxc = $env:DXC
    if (-not $dxc) {
        $kits = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
        foreach ($root in @($kits, 'C:\VulkanSDK')) {
            $rel = if ($root -eq $kits) { 'x64\dxc.exe' } else { 'Bin\dxc.exe' }
            $vers = Get-ChildItem -LiteralPath $root -Directory -ErrorAction SilentlyContinue |
                Where-Object Name -Match '^\d+\.\d+(\.\d+){0,2}$' | Sort-Object { [version]$_.Name } -Descending
            foreach ($v in $vers) {
                $c = Join-Path $v.FullName $rel
                if (Test-Path -LiteralPath $c -PathType Leaf) { $dxc = $c; break }
            }
            if ($dxc) { break }
        }
    }
    if (-not $dxc) { throw 'dxc.exe bulunamadi: Visual Studio Installer > Bireysel bilesenler > Windows 11 SDK kurulu olmali.' }
    Write-Host "DXC: $dxc"

    $env:DXC = $dxc
    $env:RUSTFLAGS = '-C target-cpu=x86-64-v3'
    Remove-Item Env:CARGO_ENCODED_RUSTFLAGS -ErrorAction SilentlyContinue
    $env:CARGO_PROFILE_RELEASE_LTO = 'fat'
    $env:CARGO_PROFILE_RELEASE_CODEGEN_UNITS = '1'
    $env:VODKA_BUILD_ID = '4b6f7a6d6f73-' + (Get-Date -Format 'yyyyMMddHHmmss')
    Write-Host "Derleniyor (kimlik $($env:VODKA_BUILD_ID)); uzun surebilir..."
    & cargo build --release --locked -p larp --target x86_64-pc-windows-msvc
    if ($LASTEXITCODE -ne 0) { throw "Derleme basarisiz (kod $LASTEXITCODE). Ayrinti: $log" }

    $exe = Join-Path $src 'target\x86_64-pc-windows-msvc\release\vodka.exe'
    if (-not (Test-Path -LiteralPath $exe)) { throw 'vodka.exe olusmadi.' }
    Copy-Item -LiteralPath $exe -Destination (Join-Path $out 'vodka.exe') -Force
    $h = (Get-FileHash -LiteralPath (Join-Path $out 'vodka.exe') -Algorithm SHA256).Hash.ToLowerInvariant()
    Set-Content -LiteralPath (Join-Path $out 'vodka.exe.sha256.txt') -Value "$h  vodka.exe" -Encoding ASCII
    Set-Content -LiteralPath (Join-Path $out 'SURUM.txt') -Value '0.7.5-kozmos4' -Encoding ASCII
    $ok = $true
    Write-Host ''
    Write-Host "TAMAM: $out\vodka.exe"
    Write-Host "SHA-256: $h"
} catch {
    Write-Host ''
    Write-Host "HATA: $($_.Exception.Message)"
} finally {
    Stop-Transcript | Out-Null
    Set-Content -LiteralPath (Join-Path $out 'durum.txt') -Value ($(if ($ok) { 'tamam' } else { 'hata' })) -Encoding ASCII
}
