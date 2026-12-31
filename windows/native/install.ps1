param(
    [ValidateSet('Install', 'Remove')] [string]$Action = 'Install',
    [switch]$MachineStep,
    [string]$ErrorLog = ''
)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$version = '1.1.1'
$displayVersion = '1.1.1'
$base = Join-Path $env:ProgramFiles 'CangjiePlus'
$destination = Join-Path $base $version
$payload = $PSScriptRoot
$setup = Join-Path $destination 'CangjiePlusSetup.exe'
$engine = Join-Path $destination 'CangjiePlusEngine.exe'
$runRegPath = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$runRegName = 'CangjiePlus'
$legacyRunRegName = 'CangjiePlusNativeTest'
$userDataDir = Join-Path $env:LOCALAPPDATA 'CangjiePlus\Rime'
$settingsIni = Join-Path $env:LOCALAPPDATA 'CangjiePlus\settings.ini'

function Run-SetupQuiet($program, $argument, $friendlyError) {
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $output = & $program $argument 2>&1
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prevPref
    }
    if ($code -ne 0) {
        $detail = ($output | Out-String).Trim()
        if ($detail) {
            throw "$friendlyError（錯誤碼：$code，$detail）"
        }
        throw "$friendlyError（錯誤碼：$code）"
    }
}

function Stop-SessionEngines([switch]$AllSessions) {
    $currentSession = (Get-Process -Id $PID).SessionId
    $procs = Get-Process -Name 'CangjiePlusEngine' -ErrorAction SilentlyContinue
    if (-not $AllSessions) {
        $procs = $procs | Where-Object { $_.SessionId -eq $currentSession }
    }
    foreach ($p in $procs) {
        try {
            Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        } catch {}
    }
    if ($procs) {
        for ($i = 0; $i -lt 50; $i++) {
            $alive = Get-Process -Name 'CangjiePlusEngine' -ErrorAction SilentlyContinue
            if (-not $AllSessions) {
                $alive = $alive | Where-Object { $_.SessionId -eq $currentSession }
            }
            if (-not $alive) { break }
            Start-Sleep -Milliseconds 100
        }
        Start-Sleep -Milliseconds 150
    }
}

function Confirm-InputProfile {
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        for ($attempt = 0; $attempt -le 5; $attempt++) {
            $output = & $setup '--verify' 2>&1
            $verification = $LASTEXITCODE
            if ($verification -eq 0) { return }
            if ($verification -ne 3) {
                $detail = ($output | Out-String).Trim()
                throw "無法載入「倉頡+」輸入法元件（錯誤碼：$verification，$detail）。"
            }
            if ($attempt -lt 5) { Start-Sleep -Seconds 1 }
        }
    } finally {
        $ErrorActionPreference = $prevPref
    }
    throw 'Windows 未能在 5 秒內完成啟用「倉頡+」輸入法。'
}

function Start-And-VerifyEngine {
    Start-Process -FilePath $engine -WorkingDirectory $destination -WindowStyle Hidden
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        for ($attempt = 0; $attempt -lt 40; $attempt++) {
            Start-Sleep -Milliseconds 250
            $check = Start-Process -FilePath $engine -ArgumentList '--check-pipe' -WorkingDirectory $destination -WindowStyle Hidden -Wait -PassThru
            if ($check.ExitCode -eq 0) { return $true }
        }
        return $false
    } finally {
        $ErrorActionPreference = $prevPref
    }
}

function Copy-FileSafe($sourcePath, $destPath, $stamp) {
    $parent = Split-Path -Parent $destPath
    if ($parent -and -not (Test-Path -LiteralPath $parent -PathType Container)) {
        New-Item -ItemType Directory -Path $parent -Force | Out-Null
    }
    if ((Test-Path -LiteralPath $destPath -PathType Leaf) -and
        (Get-FileHash -LiteralPath $sourcePath).Hash -eq (Get-FileHash -LiteralPath $destPath).Hash) {
        return
    }
    $lastErr = $null
    for ($attempt = 1; $attempt -le 8; $attempt++) {
        try {
            Copy-Item -LiteralPath $sourcePath -Destination $destPath -Force -ErrorAction Stop
            return
        } catch {
            $lastErr = $_
            Stop-SessionEngines -AllSessions
            if (Test-Path -LiteralPath $destPath -PathType Leaf) {
                $backup = "$destPath.old.$stamp.$attempt"
                try {
                    Move-Item -LiteralPath $destPath -Destination $backup -Force -ErrorAction Stop
                } catch {}
            }
            Start-Sleep -Milliseconds 350
        }
    }
    throw "無法複製檔案 $(Split-Path -Leaf $destPath)：$($lastErr.Exception.Message)"
}

if ($MachineStep) {
    try {
        $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
        $principal = [Security.Principal.WindowsPrincipal]::new($identity)
        if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
            exit 5
        }
        Stop-SessionEngines -AllSessions
        if ($Action -eq 'Install') {
            foreach ($file in @('CangjiePlusTip.dll', 'CangjiePlusSetup.exe', 'CangjiePlusEngine.exe', 'rime.dll', 'Rime\cangjie.custom.yaml')) {
                if (-not (Test-Path -LiteralPath (Join-Path $payload $file) -PathType Leaf)) {
                    throw "缺少安裝檔案：$file"
                }
            }
            # Unblock files downloaded from the internet (Mark-of-the-Web).
            Get-ChildItem -LiteralPath $payload -Recurse -File -ErrorAction SilentlyContinue |
                Unblock-File -ErrorAction SilentlyContinue

            New-Item -ItemType Directory -Path $destination -Force | Out-Null
            # Clean up any leftover renamed files from earlier in-place upgrades.
            Get-ChildItem -LiteralPath $destination -Recurse -Filter '*.old.*' -ErrorAction SilentlyContinue |
                Remove-Item -Force -ErrorAction SilentlyContinue

            $stamp = Get-Date -Format 'yyyyMMddHHmmss'
            $payloadRoot = (Resolve-Path -LiteralPath $payload).Path
            Get-ChildItem -LiteralPath $payloadRoot -Recurse -File | Where-Object {
                $_.FullName -ne (Join-Path $payloadRoot 'install.ps1')
            } | ForEach-Object {
                $rel = $_.FullName.Substring($payloadRoot.Length).TrimStart('\', '/')
                $installed = Join-Path $destination $rel
                Copy-FileSafe $_.FullName $installed $stamp
            }

            $regOk = $false
            $regErr = $null
            for ($attempt = 1; $attempt -le 3; $attempt++) {
                try {
                    Run-SetupQuiet $setup '--register' '系統層級輸入法註冊失敗'
                    $regOk = $true
                    break
                } catch {
                    $regErr = $_
                    Start-Sleep -Milliseconds 500
                }
            }
            if (-not $regOk) { throw $regErr }
        } elseif ($Action -eq 'Remove') {
            if (Test-Path -LiteralPath $setup -PathType Leaf) {
                Run-SetupQuiet $setup '--unregister' '解除輸入法註冊失敗'
            } else {
                $anySetup = Get-ChildItem -LiteralPath $base -Filter 'CangjiePlusSetup.exe' -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
                if ($anySetup) { Run-SetupQuiet $anySetup.FullName '--unregister' '解除輸入法註冊失敗' }
            }
            # Try removing program files if nothing is locking the DLL.
            try {
                if (Test-Path -LiteralPath $base) {
                    Remove-Item -LiteralPath $base -Recurse -Force -ErrorAction SilentlyContinue
                }
            } catch {}
        }
        return
    } catch {
        if ($ErrorLog) {
            try {
                [System.IO.File]::WriteAllText($ErrorLog, $_.Exception.Message, [System.Text.UTF8Encoding]::new($false))
            } catch {}
        }
        exit 1
    }
}

try {
    if (-not [Environment]::Is64BitOperatingSystem -or $env:PROCESSOR_ARCHITECTURE -ne 'AMD64') {
        throw '本安裝程式僅支援 64 位元（x64）Windows。'
    }

    Write-Host '========================================' -ForegroundColor Cyan
    if ($Action -eq 'Install') {
        Write-Host "  倉頡+ (Cangjie+) Windows $displayVersion 安裝程式" -ForegroundColor Cyan
    } else {
        Write-Host "  倉頡+ (Cangjie+) Windows $displayVersion 移除程式" -ForegroundColor Cyan
    }
    Write-Host '========================================' -ForegroundColor Cyan
    Write-Host ''

    Stop-SessionEngines

    if ($Action -eq 'Remove') {
        Write-Host '[1/3] 正在停用「倉頡+」輸入法並移除開機自啟...'
        if (Test-Path -LiteralPath $setup -PathType Leaf) {
            try { Run-SetupQuiet $setup '--disable' '停用輸入法失敗' } catch {}
        }
        try { Remove-ItemProperty -Path $runRegPath -Name $runRegName -ErrorAction SilentlyContinue } catch {}
        try { Remove-ItemProperty -Path $runRegPath -Name $legacyRunRegName -ErrorAction SilentlyContinue } catch {}

        Write-Host '[2/3] 正在解除輸入法註冊（請在彈出視窗點「是」授權）...'
        $errLog = Join-Path $env:TEMP ("cangjieplus-err-$PID.txt")
        Remove-Item -LiteralPath $errLog -Force -ErrorAction SilentlyContinue
        $arguments = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Action Remove -MachineStep -ErrorLog "{1}"' -f $PSCommandPath, $errLog
        try {
            $admin = Start-Process -FilePath "$PSHOME\powershell.exe" -Verb RunAs -ArgumentList $arguments -Wait -PassThru
        } catch {
            throw '已取消管理員授權，尚未解除註冊。'
        }
        if ($admin.ExitCode -ne 0) {
            $detail = if (Test-Path -LiteralPath $errLog) { (Get-Content -LiteralPath $errLog -Raw -Encoding UTF8).Trim() } else { '' }
            Remove-Item -LiteralPath $errLog -Force -ErrorAction SilentlyContinue
            if ($detail) { throw "解除註冊失敗：$detail" }
            throw "解除註冊失敗（錯誤碼：$($admin.ExitCode)）。"
        }
        Remove-Item -LiteralPath $errLog -Force -ErrorAction SilentlyContinue

        Write-Host '[3/3] 正在清理背景引擎...'
        Stop-SessionEngines

        Write-Host ''
        Write-Host '移除完成！已解除「倉頡+」輸入法註冊與登入自動啟動。' -ForegroundColor Green
        Write-Host "（使用者設定檔保留於 $userDataDir ，若不再需要可手動刪除。）" -ForegroundColor DarkGray
        Write-Host '建議登出並重新登入 Windows，以徹底釋放已載入的元件。' -ForegroundColor Yellow
        return
    }

    Write-Host '[1/4] 正在複製程式檔案並註冊輸入法（請在彈出視窗點「是」授權）...'
    $errLog = Join-Path $env:TEMP ("cangjieplus-err-$PID.txt")
    Remove-Item -LiteralPath $errLog -Force -ErrorAction SilentlyContinue
    $arguments = '-NoProfile -ExecutionPolicy Bypass -File "{0}" -Action Install -MachineStep -ErrorLog "{1}"' -f $PSCommandPath, $errLog
    try {
        $admin = Start-Process -FilePath "$PSHOME\powershell.exe" -Verb RunAs -ArgumentList $arguments -Wait -PassThru
    } catch {
        throw '已取消管理員授權，安裝中止。'
    }
    if ($admin.ExitCode -ne 0) {
        $detail = if (Test-Path -LiteralPath $errLog) { (Get-Content -LiteralPath $errLog -Raw -Encoding UTF8).Trim() } else { '' }
        Remove-Item -LiteralPath $errLog -Force -ErrorAction SilentlyContinue
        if ($detail) { throw "管理員註冊步驟失敗：$detail" }
        throw "管理員註冊步驟失敗（錯誤碼：$($admin.ExitCode)）。"
    }
    Remove-Item -LiteralPath $errLog -Force -ErrorAction SilentlyContinue

    Write-Host '[2/4] 正在啟用「倉頡+」輸入法...'
    Run-SetupQuiet $setup '--enable' '無法啟用「倉頡+」輸入法'
    Confirm-InputProfile

    Write-Host '[3/4] 正在設定登入自動啟動並啟動背景引擎...'
    try {
        Set-ItemProperty -Path $runRegPath -Name $runRegName -Value "`"$engine`""
        Remove-ItemProperty -Path $runRegPath -Name $legacyRunRegName -ErrorAction SilentlyContinue
    } catch {
        Write-Warning '無法寫入登入自動啟動項目（打字時仍會自動喚起背景引擎）。'
    }

    Write-Host '[4/4] 正在驗證背景引擎與字庫部署...'
    $ready = Start-And-VerifyEngine

    Write-Host ''
    if ($ready) {
        Write-Host "倉頡+ Windows $displayVersion 安裝完成！" -ForegroundColor Green
    } else {
        Write-Host "倉頡+ Windows $displayVersion 已安裝完成（背景引擎仍在初次部署字庫，請稍候數秒）。" -ForegroundColor Yellow
    }
    Write-Host ''
    Write-Host '【下一步】請先登出並重新登入 Windows，再按 Win + 空白鍵 選擇「倉頡+」即可開始打字。' -ForegroundColor Yellow
    Write-Host "【外觀微調】可雙擊 Settings.cmd 或直接編輯：$settingsIni" -ForegroundColor DarkGray
} catch {
    Write-Host ''
    Write-Host "[錯誤] $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
