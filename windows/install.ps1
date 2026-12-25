#Requires -Version 5.1
param(
    [string]$PackageRoot = "",
    [string]$TargetUserDir = "",
    [string]$WeaselDirOverride = "",
    [switch]$NonInteractive,
    [switch]$SkipWeaselControl
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$OutputEncoding = [System.Text.Encoding]::UTF8

$WeaselReleaseUrl = "https://github.com/rime/weasel/releases"

function Pause-IfInteractive {
    if (-not $NonInteractive) {
        Write-Host ""
        Read-Host "按 Enter 鍵結束視窗" | Out-Null
    }
}

function Parse-WeaselVersion {
    param([string]$FolderName)
    if ($FolderName -match '^weasel-(\d+(?:\.\d+)*)') {
        try {
            return [version]$Matches[1]
        } catch {
            return [version]"0.0"
        }
    }
    return [version]"0.0"
}

function Find-WeaselDir {
    if ($WeaselDirOverride) {
        if (Test-Path -LiteralPath $WeaselDirOverride) {
            return $WeaselDirOverride
        }
        return $null
    }

    $regPaths = @(
        "HKLM:\SOFTWARE\WOW6432Node\Rime\Weasel",
        "HKLM:\SOFTWARE\Rime\Weasel"
    )
    foreach ($rp in $regPaths) {
        try {
            if (Test-Path -LiteralPath $rp) {
                $props = Get-ItemProperty -LiteralPath $rp -ErrorAction SilentlyContinue
                if ($props -and $props.WeaselRoot) {
                    $root = $props.WeaselRoot.Trim()
                    if ((Test-Path -LiteralPath (Join-Path $root "WeaselServer.exe")) -and
                        (Test-Path -LiteralPath (Join-Path $root "WeaselDeployer.exe"))) {
                        return $root
                    }
                }
            }
        } catch {
            # Ignore restricted registry paths and continue fallback search.
        }
    }

    $candidates = @()
    foreach ($base in @("$env:ProgramFiles\Rime", "${env:ProgramFiles(x86)}\Rime")) {
        if ($base -and (Test-Path -LiteralPath $base)) {
            $dirs = Get-ChildItem -LiteralPath $base -Directory -Filter "weasel-*" -ErrorAction SilentlyContinue
            foreach ($d in $dirs) {
                if ((Test-Path -LiteralPath (Join-Path $d.FullName "WeaselServer.exe")) -and
                    (Test-Path -LiteralPath (Join-Path $d.FullName "WeaselDeployer.exe"))) {
                    $candidates += [pscustomobject]@{
                        Path    = $d.FullName
                        Version = Parse-WeaselVersion $d.Name
                    }
                }
            }
        }
    }

    if ($candidates.Count -gt 0) {
        return ($candidates | Sort-Object Version -Descending | Select-Object -First 1).Path
    }
    return $null
}

function Resolve-RimeUserDir {
    if ($TargetUserDir) {
        return $TargetUserDir
    }
    try {
        if (Test-Path -LiteralPath "HKCU:\SOFTWARE\Rime\Weasel") {
            $props = Get-ItemProperty -LiteralPath "HKCU:\SOFTWARE\Rime\Weasel" -ErrorAction SilentlyContinue
            if ($props -and $props.RimeUserDir -and $props.RimeUserDir.Trim() -ne "") {
                return $props.RimeUserDir.Trim()
            }
        }
    } catch {
        # Fallback to standard AppData\Rime if registry access is restricted.
    }
    return (Join-Path $env:APPDATA "Rime")
}

function Stop-WeaselServer {
    param([string]$WeaselDir)
    $serverExe = Join-Path $WeaselDir "WeaselServer.exe"
    if (Test-Path -LiteralPath $serverExe) {
        try {
            & $serverExe /quit | Out-Null
        } catch {
            # Ignore if server was not running.
        }
    }

    $deadline = (Get-Date).AddSeconds(5)
    while ((Get-Date) -lt $deadline) {
        $proc = Get-Process -Name "WeaselServer" -ErrorAction SilentlyContinue
        if (-not $proc) {
            return $true
        }
        Start-Sleep -Milliseconds 200
    }

    $remaining = Get-Process -Name "WeaselServer" -ErrorAction SilentlyContinue
    if ($remaining) {
        try {
            $remaining | Stop-Process -Force -ErrorAction SilentlyContinue
            Start-Sleep -Milliseconds 400
        } catch {
            return $false
        }
    }
    return (-not (Get-Process -Name "WeaselServer" -ErrorAction SilentlyContinue))
}

try {
    if (-not $PackageRoot) {
        $PackageRoot = Split-Path -Parent $PSScriptRoot
    }
    $PackageRoot = (Resolve-Path -LiteralPath $PackageRoot).Path
    $SourceRime = Join-Path $PackageRoot "Rime"

    Write-Host ""
    Write-Host "======================================================" -ForegroundColor Cyan
    Write-Host "  倉頡+（Cangjie+）Windows 一鍵安裝工具" -ForegroundColor Cyan
    Write-Host "======================================================" -ForegroundColor Cyan
    Write-Host ""

    if (-not (Test-Path -LiteralPath (Join-Path $SourceRime "cangjie.schema.yaml"))) {
        Write-Host "[錯誤] 找不到完整的 Rime 安裝資料。" -ForegroundColor Red
        Write-Host "請先將 ZIP 壓縮檔「全部解壓縮」到資料夾後，再執行 install.bat。" -ForegroundColor Yellow
        Pause-IfInteractive
        exit 1
    }

    $installedWeaselNow = $false
    $weaselDir = Find-WeaselDir

    if (-not $weaselDir -and -not $SkipWeaselControl) {
        Write-Host "[提示] 尚未偵測到 Windows 小狼毫（Weasel）輸入法。" -ForegroundColor Yellow
        $wingetCmd = Get-Command winget -ErrorAction SilentlyContinue

        if ($NonInteractive) {
            Write-Host "[錯誤] 非互動模式下未偵測到小狼毫，請先安裝小狼毫後再執行。" -ForegroundColor Red
            exit 1
        }

        if ($wingetCmd) {
            Write-Host ""
            Write-Host "請選擇接下來的方式："
            Write-Host "  [Y] 使用 Windows 內建 winget 一鍵安裝小狼毫（Rime.Weasel）並繼續安裝倉頡+（推薦）" -ForegroundColor Green
            Write-Host "  [W] 開啟小狼毫官方下載頁面（手動安裝完後，再執行一次 install.bat）"
            Write-Host "  [N] 取消安裝"
            Write-Host ""
            $choice = (Read-Host "請輸入選項 [Y/w/n]（直接按 Enter 預設為 Y）").Trim().ToLowerInvariant()
            if ($choice -eq "" -or $choice -eq "y") {
                Write-Host ""
                Write-Host "正在透過 winget 安裝小狼毫（若出現系統權限確認視窗，請點選「是」）..." -ForegroundColor Cyan
                $wingetProc = Start-Process -FilePath $wingetCmd.Source `
                    -ArgumentList @("install", "--id", "Rime.Weasel", "-e", "--accept-source-agreements", "--accept-package-agreements") `
                    -Wait -PassThru
                if ($wingetProc.ExitCode -eq 0) {
                    Start-Sleep -Seconds 1
                    $weaselDir = Find-WeaselDir
                    if ($weaselDir) {
                        $installedWeaselNow = $true
                        Write-Host "小狼毫安裝完成：$weaselDir" -ForegroundColor Green
                    }
                }
                if (-not $weaselDir) {
                    Write-Host ""
                    Write-Host "[提醒] 透過 winget 安裝小狼毫未完成，或系統尚未寫入安裝路徑。" -ForegroundColor Yellow
                    $openWeb = (Read-Host "要開啟小狼毫官方下載頁面手動安裝嗎？[Y/n]").Trim().ToLowerInvariant()
                    if ($openWeb -eq "" -or $openWeb -eq "y") {
                        Start-Process $WeaselReleaseUrl
                    }
                    Write-Host "請完成小狼毫安裝後，再雙擊一次 install.bat 即可完成倉頡+ 安裝。"
                    Pause-IfInteractive
                    exit 1
                }
            } elseif ($choice -eq "w") {
                Start-Process $WeaselReleaseUrl
                Write-Host "已開啟小狼毫下載頁面。請完成安裝後，再雙擊一次 install.bat。"
                Pause-IfInteractive
                exit 0
            } else {
                Write-Host "已取消安裝。"
                Pause-IfInteractive
                exit 0
            }
        } else {
            Write-Host "這台電腦未偵測到 winget，請先手動下載並安裝小狼毫（x64 版本）："
            Write-Host "  $WeaselReleaseUrl"
            Write-Host ""
            $openWeb = (Read-Host "要現在自動開啟下載頁面嗎？[Y/n]").Trim().ToLowerInvariant()
            if ($openWeb -eq "" -or $openWeb -eq "y") {
                Start-Process $WeaselReleaseUrl
            }
            Write-Host "安裝完小狼毫後，再雙擊一次 install.bat 即可完成倉頡+ 安裝。"
            Pause-IfInteractive
            exit 0
        }
    }

    $rimeUserDir = Resolve-RimeUserDir
    if (-not $SkipWeaselControl) {
        Write-Host "[1/4] 偵測到小狼毫：$weaselDir" -ForegroundColor Green
    } else {
        Write-Host "[1/4] 測試模式：略過小狼毫行程控制" -ForegroundColor Yellow
    }
    Write-Host "      使用者資料夾：$rimeUserDir"

    if (-not $SkipWeaselControl) {
        Write-Host "[2/4] 正在暫時退出小狼毫算法服務，避免檔案被鎖定..."
        $stopped = Stop-WeaselServer -WeaselDir $weaselDir
        if (-not $stopped) {
            Write-Host "[錯誤] 無法關閉小狼毫算法服務，請先對右下角小狼毫圖示按右鍵 →「退出算法服務」，再重試。" -ForegroundColor Red
            Pause-IfInteractive
            exit 1
        }
    } else {
        Write-Host "[2/4] 測試模式：略過退出算法服務"
    }

    $backupDir = $null
    if (Test-Path -LiteralPath $rimeUserDir) {
        $existing = Get-ChildItem -LiteralPath $rimeUserDir -Force -ErrorAction SilentlyContinue
        if ($existing -and $existing.Count -gt 0) {
            $timestamp = Get-Date -Format "yyyyMMdd_HHmmss"
            $backupDir = "${rimeUserDir}_backup_${timestamp}"
            Write-Host "[3/4] 偵測到既有 Rime 設定，先備份至：$backupDir" -ForegroundColor Yellow
            New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
            Copy-Item -Path (Join-Path $rimeUserDir "*") -Destination $backupDir -Recurse -Force
        } else {
            Write-Host "[3/4] 準備複製倉頡+ 設定檔..."
        }
    } else {
        Write-Host "[3/4] 建立使用者資料夾並複製倉頡+ 設定檔..."
        New-Item -ItemType Directory -Path $rimeUserDir -Force | Out-Null
    }

    Copy-Item -Path (Join-Path $SourceRime "*") -Destination $rimeUserDir -Recurse -Force

    # Clean up obsolete legacy prediction database from v1.07.1 and earlier.
    $legacyPredict = Join-Path $rimeUserDir "predict-zht.db"
    if (Test-Path -LiteralPath $legacyPredict) {
        Remove-Item -LiteralPath $legacyPredict -Force -ErrorAction SilentlyContinue
    }

    if (-not $SkipWeaselControl) {
        Write-Host "[4/4] 正在重新啟動小狼毫並執行「重新部署」（約需數秒）..."
        Start-Process -FilePath (Join-Path $weaselDir "WeaselServer.exe") -WorkingDirectory $weaselDir
        Start-Sleep -Milliseconds 1000
        $deployProc = Start-Process -FilePath (Join-Path $weaselDir "WeaselDeployer.exe") `
            -ArgumentList "/deploy" -WorkingDirectory $weaselDir -Wait -PassThru
        if ($deployProc.ExitCode -ne 0) {
            Write-Host "[提醒] 自動部署回傳代碼 $($deployProc.ExitCode)，請對右下角小狼毫圖示按右鍵 →「重新部署」確認。" -ForegroundColor Yellow
        }
    } else {
        Write-Host "[4/4] 測試模式：略過重啟與部署"
    }

    Write-Host ""
    Write-Host "======================================================" -ForegroundColor Green
    Write-Host "  安裝完成！已部署「倉頡+」輸入法。" -ForegroundColor Green
    Write-Host "======================================================" -ForegroundColor Green
    if ($backupDir) {
        Write-Host "舊設定已備份於：$backupDir"
    }
    Write-Host ""
    Write-Host "常用按鍵提醒："
    Write-Host "  - Win + 空白鍵        切換輸入法至小狼毫（倉頡+）"
    Write-Host "  - Z 或 *（組字中）    萬用字元查字（常用字優先並顯示字根）"
    Write-Host "  - 單按 Z              開啟常用全形標點選單"
    Write-Host "  - 單按 ~（Esc 下方）  注音反查字根（未按聲調 ⇧1-⇧5，按聲調轉 1-5）"
    Write-Host "  - F4                  開啟設定選單（切換擴充字庫／聯想詞）"
    if ($installedWeaselNow) {
        Write-Host ""
        Write-Host "[提醒] 因本次為初次安裝小狼毫，建議重新登入或重開機，確保所有應用程式皆能正常切換使用。" -ForegroundColor Yellow
    }

    Pause-IfInteractive
    exit 0
} catch {
    Write-Host ""
    Write-Host "[錯誤] 安裝過程發生異常：$($_.Exception.Message)" -ForegroundColor Red
    Write-Host "您也可參考同資料夾內的「安裝與還原說明.txt」進行手動安裝。" -ForegroundColor Yellow
    Pause-IfInteractive
    exit 1
}
