# Started by the game under WSL (src/client/pointer.cpp). While the game asks for
# it, keeps the Windows cursor in the middle of the game's window and writes how
# far it was moved, with "on" and "off" when it takes it and leaves it.
# Input: "1" holds, "0" lets go; it ends when the input does.
Add-Type -TypeDefinition @"
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;

public static class LastBulletMouse
{
    [StructLayout(LayoutKind.Sequential)] struct Point { public int X, Y; }
    [StructLayout(LayoutKind.Sequential)] struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] static extern bool GetCursorPos(out Point p);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr window, out Rect r);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint ms);

    static volatile bool hold, done;
    static volatile int asked;

    static void Listen()
    {
        string line;
        while ((line = Console.In.ReadLine()) != null)
        {
            hold = line.Trim() == "1";
            asked++;
        }
        done = true;
    }
    // WSLg's windows belong to its remote desktop client.
    static bool Ours(IntPtr window)
    {
        uint id;
        GetWindowThreadProcessId(window, out id);
        try { using (var p = Process.GetProcessById((int)id)) return p.ProcessName == "msrdc"; }
        catch (ArgumentException) { return false; }
    }
    public static void Run()
    {
        SetProcessDPIAware();
        timeBeginPeriod(1);
        var listener = new Thread(Listen);
        listener.IsBackground = true;
        listener.Start();
        var output = Console.Out;
        IntPtr window = IntPtr.Zero;
        Point rest = new Point();
        int answered = 0;
        bool resting = false, told = false;
        while (!done)
        {
            if (told != resting)
            {
                told = resting;
                output.Write(told ? "on\n" : "off\n");
                output.Flush();
            }
            Thread.Sleep(hold ? 2 : 15);
            if (!hold) { resting = false; continue; }
            IntPtr front = GetForegroundWindow();
            if (answered != asked)
            {
                answered = asked;
                window = Ours(front) ? front : IntPtr.Zero;
                resting = false;
            }
            // Another window in front, by Alt+Tab or a notice: leave the cursor alone.
            if (window == IntPtr.Zero || front != window)
            {
                if (window == IntPtr.Zero && Ours(front)) window = front;
                resting = false;
                continue;
            }
            Point now;
            if (!GetCursorPos(out now)) { resting = false; continue; }
            if (resting && now.X == rest.X && now.Y == rest.Y) continue;
            if (resting)
            {
                output.Write((now.X - rest.X) + " " + (now.Y - rest.Y) + "\n");
                output.Flush();
            }
            Rect r;
            resting = GetWindowRect(window, out r) && SetCursorPos((r.Left + r.Right) / 2, (r.Top + r.Bottom) / 2) &&
                      GetCursorPos(out rest);
        }
    }
}
"@
[LastBulletMouse]::Run()
