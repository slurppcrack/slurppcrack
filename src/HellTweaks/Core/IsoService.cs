using System.IO;
using HellTweaks.Models;

namespace HellTweaks.Core;

/// <summary>Монтирование ISO и чтение редакций из образа.</summary>
public sealed class IsoService
{
    private readonly CommandRunner _runner;

    public IsoService(CommandRunner runner)
    {
        _runner = runner;
    }

    public async Task<string> MountAsync(string isoPath, CancellationToken ct = default)
    {
        string script =
            $"$v = Mount-DiskImage -ImagePath '{Quote(isoPath)}' -PassThru | Get-Volume; Write-Output $v.DriveLetter";

        var result = await _runner.RunAsync(
            "powershell.exe",
            $"-NoProfile -ExecutionPolicy Bypass -Command \"{script}\"",
            ct);

        string? letter = result.Output
            .Select(l => l.Trim())
            .LastOrDefault(l => l.Length == 1 && char.IsLetter(l[0]));

        if (letter is not null)
            return letter;

        if (_runner.DryRun)
            return "X";

        throw new InvalidOperationException("Не удалось смонтировать ISO. Проверьте путь к файлу.");
    }

    public async Task DismountAsync(string isoPath, CancellationToken ct = default)
    {
        await _runner.RunAsync(
            "powershell.exe",
            $"-NoProfile -ExecutionPolicy Bypass -Command \"Dismount-DiskImage -ImagePath '{Quote(isoPath)}' | Out-Null\"",
            ct,
            throwOnError: false);
    }

    /// <summary>Читает список редакций из ISO (монтирует, читает, размонтирует).</summary>
    public async Task<IReadOnlyList<ImageEdition>> InspectAsync(string isoPath, CancellationToken ct = default)
    {
        string drive = await MountAsync(isoPath, ct);
        try
        {
            string wim = FindInstallImage(drive + ":\\", allowMissing: _runner.DryRun);
            var result = await _runner.RunAsync("dism.exe", $"/Get-WimInfo /WimFile:\"{wim}\"", ct);
            return WimInfoParser.Parse(string.Join(Environment.NewLine, result.Output));
        }
        finally
        {
            await DismountAsync(isoPath, CancellationToken.None);
        }
    }

    /// <summary>Ищет sources\install.wim или sources\install.esd в корне образа.</summary>
    public static string FindInstallImage(string rootDir, bool allowMissing)
    {
        string wim = Path.Combine(rootDir, "sources", "install.wim");
        if (File.Exists(wim)) return wim;

        string esd = Path.Combine(rootDir, "sources", "install.esd");
        if (File.Exists(esd)) return esd;

        if (allowMissing) return wim;
        throw new FileNotFoundException("В образе нет sources\\install.wim или sources\\install.esd.");
    }

    private static string Quote(string s) => s.Replace("'", "''");
}
