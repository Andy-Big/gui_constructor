param([int]$Steps = 1)

Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public class GuZoom {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr hWnd, out RECT r);
    public struct RECT { public int Left, Top, Right, Bottom; }
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr hwndParent, EnumProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern int GetClassName(IntPtr hWnd, StringBuilder lpClassName, int nMaxCount);
}
"@

$script:best = [IntPtr]::Zero
$script:bestArea = 0
$cb = [GuZoom+EnumProc]{
    param($hwnd, $lp)
    $r = New-Object GuZoom+RECT
    if ([GuZoom]::GetClientRect($hwnd, [ref]$r)) {
        $area = ($r.Right - $r.Left) * ($r.Bottom - $r.Top)
        if ($area -gt $script:bestArea) {
            $script:bestArea = $area
            $script:best = $hwnd
        }
    }
    return $true
}

$p = Get-Process -Name gui_construct -ErrorAction SilentlyContinue | Select-Object -First 1
if ($null -eq $p) { exit 1 }
$hMain = $p.MainWindowHandle
[GuZoom]::SetForegroundWindow($hMain) | Out-Null
[GuZoom]::EnumChildWindows($hMain, $cb, [IntPtr]::Zero) | Out-Null
$hTarget = if ($script:best -ne [IntPtr]::Zero) { $script:best } else { $hMain }

$cr = New-Object GuZoom+RECT
[GuZoom]::GetClientRect($hTarget, [ref]$cr) | Out-Null
$cx = ($cr.Left + $cr.Right) / 2
$cy = ($cr.Top + $cr.Bottom) / 2

$MK_CONTROL = 8
for ($i = 0; $i -lt $Steps; $i++) {
    $wParam = [IntPtr]::new((([uint32]120) -shl 16) -bor $MK_CONTROL)
    $lParam = [IntPtr]::new((([int]$cy -band 0xffff) -shl 16) -bor ([int]$cx -band 0xffff))
    [GuZoom]::SendMessage($hTarget, 0x020A, $wParam, $lParam) | Out-Null
    Start-Sleep -Milliseconds 80
}
Write-Output ("wheel x$Steps hwnd=" + $hTarget)