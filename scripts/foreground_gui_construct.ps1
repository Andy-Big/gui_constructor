Add-Type @"
using System;
using System.Runtime.InteropServices;
public class GuWin {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
}
"@
$p = Get-Process -Name gui_construct -ErrorAction SilentlyContinue | Select-Object -First 1
if ($null -eq $p -or $p.MainWindowHandle -eq [IntPtr]::Zero) {
    Write-Output "no window"
    exit 1
}
[GuWin]::ShowWindow($p.MainWindowHandle, 9) | Out-Null
[GuWin]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
Write-Output $p.MainWindowTitle