Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

# 窗口定位所需的 Win32 接口
$sig = @'
using System;
using System.Runtime.InteropServices;
public class WinApi {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
  public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
}
'@
Add-Type -TypeDefinition $sig

$exe = "d:\代码存储\代码仓库\星屑弹幕\build\bin\Release\星屑弹幕.exe"
$out = "D:\agent\working_station\星屑弹幕\临时"
New-Item -ItemType Directory -Force -Path $out | Out-Null

$proc = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru
Start-Sleep -Seconds 3

$wshell = New-Object -ComObject WScript.Shell
$null = $wshell.AppActivate("星屑弹幕")
Start-Sleep -Milliseconds 800

# 主菜单按 ESC 呼出设置浮层
$wshell.SendKeys("{ESC}")
Start-Sleep -Seconds 2

$proc.Refresh()
$h = $proc.MainWindowHandle
$r = New-Object WinApi+RECT
[WinApi]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.Right - $r.Left
$ht = $r.Bottom - $r.Top
$scr = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
Write-Output "window x=$($r.Left) y=$($r.Top) w=$w h=$ht | screen w=$($scr.Width) h=$($scr.Height)"

$bmp = New-Object System.Drawing.Bitmap($w, $ht)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size($w, $ht)))
$bmp.Save("$out\设置面板.png", [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose()
$bmp.Dispose()

Stop-Process -Id $proc.Id -Force
Write-Output "saved: $out\设置面板.png"
