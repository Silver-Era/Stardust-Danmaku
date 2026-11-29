param(
    [string]$Exe,
    [string]$OutDir,
    [string]$OutName,
    [string]$Title,
    [string]$SendKeys = "{ESC}",
    [int]$AfterKeysSeconds = 2,
    [string]$LogFile = "",
    [string]$SendKeys2 = "",
    [int]$AfterKeys2Seconds = 2,
    [double]$ClickFracX = -1,
    [double]$ClickFracY = -1,
    [int]$ClickTimes = 0,
    [int]$ClickIntervalSeconds = 2
)

# ASCII-only script on purpose: PowerShell 5.1 reads .ps1 with the local ANSI
# code page, so any non-ASCII byte inside the file may swallow the newline.
# All Chinese paths / window titles are passed in as command-line parameters.

# Make this helper process DPI aware first, otherwise window rects and screen
# capture live in the virtualized coordinate space and the shot is misaligned.
$dpiSig = @'
using System;
using System.Runtime.InteropServices;
public class DpiApi {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
'@
Add-Type -TypeDefinition $dpiSig
[void][DpiApi]::SetProcessDPIAware()

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$sig = @'
using System;
using System.Runtime.InteropServices;
public class WinApi {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
  public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
}
'@
Add-Type -TypeDefinition $sig

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

if ($LogFile -ne "") {
    $proc = Start-Process -FilePath $Exe -WorkingDirectory (Split-Path $Exe) -PassThru -RedirectStandardOutput $LogFile
} else {
    $proc = Start-Process -FilePath $Exe -WorkingDirectory (Split-Path $Exe) -PassThru
}
if ($proc -eq $null) { Write-Output "FAIL: cannot start"; exit 1 }
Start-Sleep -Seconds 3

$wshell = New-Object -ComObject WScript.Shell
$null = $wshell.AppActivate($Title)
Start-Sleep -Milliseconds 900

if ($SendKeys -ne "") {
    $wshell.SendKeys($SendKeys)
    Start-Sleep -Seconds $AfterKeysSeconds
}

if ($SendKeys2 -ne "") {
    $wshell.SendKeys($SendKeys2)
    Start-Sleep -Seconds $AfterKeys2Seconds
}

# Optional repeated left click at a fixed fraction of the window rect.
# Used to dismiss the level-up card overlay (it blocks the game until clicked).
if ($ClickTimes -gt 0 -and $ClickFracX -ge 0 -and $ClickFracY -ge 0) {
    $mouseSig = @'
using System;
using System.Runtime.InteropServices;
public class MouseApi {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int X, int Y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint dwFlags, uint dx, uint dy, uint dwData, IntPtr dwExtraInfo);
}
'@
    Add-Type -TypeDefinition $mouseSig

    for ($i = 0; $i -lt $ClickTimes; $i++) {
        $proc.Refresh()
        $wr = New-Object WinApi+RECT
        [WinApi]::GetWindowRect($proc.MainWindowHandle, [ref]$wr) | Out-Null
        $ww = $wr.Right - $wr.Left
        $wh = $wr.Bottom - $wr.Top
        $cx = $wr.Left + [int]($ww * $ClickFracX)
        $cy = $wr.Top + [int]($wh * $ClickFracY)
        [void][MouseApi]::SetCursorPos($cx, $cy)
        Start-Sleep -Milliseconds 120
        [MouseApi]::mouse_event(0x0002, 0, 0, 0, [IntPtr]::Zero)
        Start-Sleep -Milliseconds 60
        [MouseApi]::mouse_event(0x0004, 0, 0, 0, [IntPtr]::Zero)
        Start-Sleep -Seconds $ClickIntervalSeconds
    }
}

$proc.Refresh()
$h = $proc.MainWindowHandle
$r = New-Object WinApi+RECT
[WinApi]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.Right - $r.Left
$ht = $r.Bottom - $r.Top
$scr = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
Write-Output ("window x={0} y={1} w={2} h={3} | screen w={4} h={5}" -f $r.Left, $r.Top, $w, $ht, $scr.Width, $scr.Height)

if ($w -gt 0 -and $ht -gt 0) {
    $bmp = New-Object System.Drawing.Bitmap($w, $ht)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size($w, $ht)))
    $target = Join-Path $OutDir $OutName
    $bmp.Save($target, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bmp.Dispose()
    Write-Output ("saved: {0}" -f $target)
}

Stop-Process -Id $proc.Id -Force
Write-Output "done"
