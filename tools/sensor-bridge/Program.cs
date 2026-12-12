using System.Globalization;
using LibreHardwareMonitor.Hardware;

var computer = new Computer { IsCpuEnabled = true, IsGpuEnabled = true };
computer.Open();

// Exit when SystemPulse closes our input (or crashes).
var stop = new ManualResetEventSlim();
new Thread(() => { while (Console.In.ReadLine() != null) { } stop.Set(); }) { IsBackground = true }.Start();

do
{
    float? cpu = null, gpu = null;
    foreach (var hw in computer.Hardware)
    {
        hw.Update();
        bool isCpu = hw.HardwareType == HardwareType.Cpu;
        foreach (var sensor in hw.Sensors)
        {
            if (sensor.SensorType != SensorType.Temperature || sensor.Value is not float v || v <= 0)
                continue;
            if (sensor.Name.Contains("Distance") || sensor.Name.Contains("TjMax"))
                continue;
            if (isCpu) cpu = Math.Max(cpu ?? 0, v);
            else gpu = Math.Max(gpu ?? 0, v);
        }
    }

    var inv = CultureInfo.InvariantCulture;
    Console.WriteLine($"cpu={cpu?.ToString("F1", inv)};gpu={gpu?.ToString("F1", inv)}");
    Console.Out.Flush();
} while (!stop.Wait(1000));

computer.Close();
