param(
    [int] $Delta = 120
)

Add-Type @"
using System;
using System.Runtime.InteropServices;
public class GuInput {
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr hWnd, ref POINT pt);
    public struct POINT { public int X; public int Y; }
}
"@

$p = Get-Process -Name gui_construct -ErrorAction SilentlyContinue | Select-Object -First 1
if ($null -eq $p) { exit 1 }
$h = $p.MainWindowHandle
[GuInput]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 200

$pt = New-Object GuInput+POINT
$pt.X = 500
$pt.Y = 350
[GuInput]::ClientToScreen($h, [ref]$pt) | Out-Null

$MK_CONTROL = 8
$wParam = [IntPtr]::new((([uint32]$Delta -band 0xffff) -shl 16) -bor $MK_CONTROL)
$lParam = [IntPtr]::new((($pt.Y -band 0xffff) -shl 16) -bor ($pt.X -band 0xffff))

[GuInput]::SendMessage($h, 0x020A, $wParam, $lParam) | Out-Null
Write-Output ("wheel to " + $p.MainWindowTitle)