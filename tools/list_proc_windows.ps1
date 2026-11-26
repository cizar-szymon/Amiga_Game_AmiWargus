# Lists ALL top-level windows of one process (also hidden ones): handle, class, visible, enabled, owner, size, title.
# Usage: list_proc_windows.ps1 <pid>
param([int]$ProcId)
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public class AmiwWin2 {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr GetWindow(IntPtr h, uint cmd);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
}
"@
$rows = New-Object System.Collections.ArrayList
$cb = [AmiwWin2+EnumProc] {
    param($h, $l)
    $p = 0
    [void][AmiwWin2]::GetWindowThreadProcessId($h, [ref]$p)
    if ($p -eq $ProcId) {
        $t = New-Object Text.StringBuilder 300
        $c = New-Object Text.StringBuilder 100
        [void][AmiwWin2]::GetWindowText($h, $t, 300)
        [void][AmiwWin2]::GetClassName($h, $c, 100)
        $r = New-Object AmiwWin2+RECT
        [void][AmiwWin2]::GetWindowRect($h, [ref]$r)
        [void]$rows.Add([pscustomobject]@{
            Hwnd = ('{0:X}' -f $h.ToInt64()); Class = $c.ToString()
            Visible = [AmiwWin2]::IsWindowVisible($h); Enabled = [AmiwWin2]::IsWindowEnabled($h)
            Owner = ('{0:X}' -f ([AmiwWin2]::GetWindow($h, 4)).ToInt64())
            Rect = ('{0},{1} {2}x{3}' -f $r.L, $r.T, ($r.R - $r.L), ($r.B - $r.T)); Title = $t.ToString()
        })
    }
    return $true
}
[void][AmiwWin2]::EnumWindows($cb, [IntPtr]::Zero)
$rows | Format-Table -AutoSize -Wrap | Out-String -Width 220
