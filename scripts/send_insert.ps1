Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public class GuKey {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    public delegate bool EnumProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr hwndParent, EnumProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern int GetClassName(IntPtr hWnd, StringBuilder lpClassName, int nMaxCount);
}
"@

$script:deepest = [IntPtr]::Zero
$script:maxArea = 0

$enum = [GuKey+EnumProc]{
    param($h, $l)
    $sb = New-Object System.Text.StringBuilder 256
    [GuKey]::GetClassName($h, $sb, 256) | Out-Null
    return $true
}

$p = Get-Process -Name gui_construct -ErrorAction SilentlyContinue | Select-Object -First 1
if ($null -eq $p) { exit 1 }
$hMain = $p.MainWindowHandle
[GuKey]::SetForegroundWindow($hMain) | Out-Null
Start-Sleep -Milliseconds 150

$VK_INSERT = 0x2D
$lParamKey = [IntPtr]::new(0x52000001) # scan code generic
[GuKey]::PostMessage($hMain, 0x0100, [IntPtr]$VK_INSERT, $lParamKey) | Out-Null
[GuKey]::PostMessage($hMain, 0x0101, [IntPtr]$VK_INSERT, $lParamKey) | Out-Null
Write-Output "insert sent"