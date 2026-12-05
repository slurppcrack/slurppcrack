using System.IO;
using System.Security.Principal;
using System.Text.RegularExpressions;
using HellTweaks.Models;

namespace HellTweaks.Core;

/// <summary>
/// Полный цикл сборки:
/// ISO → копия → экспорт редакции → монтирование → удаление компонентов →
/// профиль/обои/папки → очистка WinSxS → сжатие → autounattend.xml → новый ISO.
/// </summary>
public sealed class BuildPipeline
{
    private const int TotalSteps = 12;
    private const string OscdImgPath =
        @"C:\Program Files (x86)\Windows Kits\10\Assessment and Deployment Kit\Deployment Tools\amd64\Oscdimg\oscdimg.exe";

    private readonly CommandRunner _run;
    private readonly IsoService _iso;
    private readonly Action<string> _log;
    private int _step;

    public BuildPipeline(CommandRunner run, Action<string> log)
    {
        _run = run;
        _iso = new IsoService(run);
        _log = log;
    }

    private bool Live => !_run.DryRun;

    public async Task RunAsync(BuildProfile p, CancellationToken ct = default)
    {
        Validate(p);
        if (Live && !IsAdministrator())
            throw new InvalidOperationException("Запустите Hell Tweaks от имени администратора.");

        string isoDir = Path.Combine(p.WorkDir, "iso");
        string mountDir = Path.Combine(p.WorkDir, "mount");
        string baseWim = Path.Combine(p.WorkDir, "base.wim");
        string sourcesDir = Path.Combine(isoDir, "sources");

        // 1. Проверка версии образа
        Step("Проверка образа (минимум Windows 11 25H2)");
        var editions = await _iso.InspectAsync(p.SourceIso, ct);
        var edition = editions.FirstOrDefault(e => e.Index == p.EditionIndex);
        if (edition is not null)
        {
            VersionPolicy.Ensure(edition);
            _log($"  Выбрано: {edition.Display}");
        }
        else if (Live)
        {
            throw new InvalidOperationException($"В образе нет редакции с индексом {p.EditionIndex}.");
        }

        // 2. Копия файлов ISO (образ только для чтения, нужна запись)
        Step("Копирование файлов ISO во временную папку");
        Ensure(p.WorkDir);
        Ensure(isoDir);
        string drive = await _iso.MountAsync(p.SourceIso, ct);
        try
        {
            await _run.RunAsync("robocopy.exe",
                $"{drive}:\\ \"{isoDir}\" /E /R:1 /W:1 /NFL /NDL /NJH /NJS /NP",
                ct, true, Enumerable.Range(0, 8).ToArray());
        }
        finally
        {
            await _iso.DismountAsync(p.SourceIso, CancellationToken.None);
        }
        await _run.RunAsync("attrib.exe", $"-r -h -s \"{isoDir}\\*\" /s /d", ct, false);

        // 3. Экспорт выбранной редакции в один рабочий WIM
        Step("Экспорт выбранной редакции");
        await _run.RunAsync("dism.exe", "/Cleanup-Wim", ct, false); // убрать «висящие» монтирования
        string source = IsoService.FindInstallImage(isoDir, allowMissing: !Live);
        DeleteIfExists(baseWim);
        await _run.RunAsync("dism.exe",
            $"/Export-Image /SourceImageFile:\"{source}\" /SourceIndex:{p.EditionIndex} /DestinationImageFile:\"{baseWim}\" /Compress:none",
            ct);

        // 4. Монтирование
        Step("Монтирование образа");
        Ensure(mountDir);
        await _run.RunAsync("dism.exe",
            $"/Mount-Image /ImageFile:\"{baseWim}\" /Index:1 /MountDir:\"{mountDir}\"", ct);

        bool mounted = true;
        try
        {
            // 5. Удаление компонентов
            Step("Удаление выбранных компонентов");
            await RemoveComponentsAsync(p, mountDir, ct);

            // 6. Обои и профиль по умолчанию
            Step("Обои по умолчанию");
            await ApplyWallpaperAsync(p, mountDir, ct);

            // 7. Папки
            Step("Папки на диске C:");
            foreach (var folder in p.Folders.Where(IsValidFolderName))
            {
                _log($"  C:\\{folder}");
                if (Live) Directory.CreateDirectory(Path.Combine(mountDir, folder));
            }

            // 8. Очистка WinSxS
            Step("Очистка компонентов (WinSxS)");
            if (p.CleanupWinSxS)
            {
                await _run.RunAsync("dism.exe",
                    $"/Image:\"{mountDir}\" /Cleanup-Image /StartComponentCleanup /ResetBase", ct);
            }
            else
            {
                _log("  пропущено");
            }

            // 9. Сохранение изменений
            Step("Сохранение изменений образа");
            await _run.RunAsync("dism.exe", $"/Unmount-Image /MountDir:\"{mountDir}\" /Commit", ct);
            mounted = false;
        }
        catch
        {
            if (mounted)
                await _run.RunAsync("dism.exe", $"/Unmount-Image /MountDir:\"{mountDir}\" /Discard",
                    CancellationToken.None, false);
            throw;
        }

        // 10. Сжатие
        string outName = p.Compression == CompressionMode.Recovery ? "install.esd" : "install.wim";
        string compress = p.Compression == CompressionMode.Recovery ? "recovery" : "max";
        Step($"Сжатие образа ({(p.Compression == CompressionMode.Recovery ? "ESD, минимальный размер" : "WIM, max")})");
        DeleteIfExists(Path.Combine(sourcesDir, "install.wim"));
        DeleteIfExists(Path.Combine(sourcesDir, "install.esd"));
        await _run.RunAsync("dism.exe",
            $"/Export-Image /SourceImageFile:\"{baseWim}\" /SourceIndex:1 /DestinationImageFile:\"{Path.Combine(sourcesDir, outName)}\" /Compress:{compress}",
            ct);

        // 11. autounattend.xml
        Step("Файл автоустановки autounattend.xml");
        if (Live)
            UnattendBuilder.Save(p, Path.Combine(isoDir, "autounattend.xml"));
        else
            _log("  (тестовый режим: файл не создаётся)");

        // 12. ISO
        Step("Сборка нового ISO (oscdimg)");
        if (Live && !File.Exists(OscdImgPath))
            throw new InvalidOperationException(
                "Не найден oscdimg.exe. Установите Windows ADK (компонент «Deployment Tools») с сайта Microsoft.");

        string etfs = Path.Combine(isoDir, "boot", "etfsboot.com");
        string efisys = Path.Combine(isoDir, "efi", "microsoft", "boot", "efisys.bin");
        if (Live)
        {
            Ensure(Path.GetDirectoryName(p.OutputIso)!);
            DeleteIfExists(p.OutputIso);
        }
        await _run.RunAsync(OscdImgPath,
            $"-m -o -u2 -udfver102 -lHELLTWEAKS -bootdata:2#p0,e,b\"{etfs}\"#pEF,e,b\"{efisys}\" \"{isoDir}\" \"{p.OutputIso}\"",
            ct);

        if (Live && File.Exists(p.OutputIso))
        {
            double gb = new FileInfo(p.OutputIso).Length / 1024d / 1024d / 1024d;
            _log($"Готово: {p.OutputIso} ({gb:F2} ГБ)");
        }
        else if (!Live)
        {
            _log("Тестовый режим завершён. Ничего не изменено.");
        }
    }

    private async Task RemoveComponentsAsync(BuildProfile p, string mountDir, CancellationToken ct)
    {
        var selected = p.RemovedComponentIds
            .Select(DebloatCatalog.Find)
            .OfType<ComponentItem>()
            .ToList();

        List<string> provisioned = new();
        if (selected.Any(c => c.Kind == ComponentKind.AppX))
            provisioned = await ListProvisionedAppxAsync(mountDir, ct);

        foreach (var c in selected)
        {
            if (c.Kind == ComponentKind.AppX)
            {
                string? full = provisioned.FirstOrDefault(n =>
                    n.StartsWith(c.Id + "_", StringComparison.OrdinalIgnoreCase));
                if (full is null)
                {
                    _log($"  {c.Title}: нет в образе, пропуск");
                    continue;
                }
                await _run.RunAsync("dism.exe",
                    $"/Image:\"{mountDir}\" /Remove-ProvisionedAppxPackage /PackageName:{full}", ct, false);
            }
            else if (c.Kind == ComponentKind.Capability)
            {
                await _run.RunAsync("dism.exe",
                    $"/Image:\"{mountDir}\" /Remove-Capability /CapabilityName:{c.Id}", ct, false);
            }
            else
            {
                await _run.RunAsync("dism.exe",
                    $"/Image:\"{mountDir}\" /Disable-Feature /FeatureName:{c.Id} /Remove", ct, false);
            }
        }
    }

    private async Task<List<string>> ListProvisionedAppxAsync(string mountDir, CancellationToken ct)
    {
        var result = await _run.RunAsync("dism.exe",
            $"/Image:\"{mountDir}\" /Get-ProvisionedAppxPackages", ct);

        var names = new List<string>();
        foreach (var line in result.Output)
        {
            var m = Regex.Match(line, @"^\s*(?:PackageName|Имя пакета)\s*:\s*(\S+)");
            if (m.Success) names.Add(m.Groups[1].Value);
        }
        return names;
    }

    private async Task ApplyWallpaperAsync(BuildProfile p, string mountDir, CancellationToken ct)
    {
        if (string.IsNullOrWhiteSpace(p.WallpaperPath))
        {
            _log("  пропущено (обои не выбраны)");
            return;
        }

        string ext = Path.GetExtension(p.WallpaperPath).ToLowerInvariant();
        string fileName = "wallpaper" + ext;
        string destDir = Path.Combine(mountDir, "Windows", "Web", "Wallpaper", "HellTweaks");
        string winPath = @"C:\Windows\Web\Wallpaper\HellTweaks\" + fileName;

        if (Live)
        {
            Directory.CreateDirectory(destDir);
            File.Copy(p.WallpaperPath, Path.Combine(destDir, fileName), overwrite: true);
        }

        // Профиль по умолчанию: новые пользователи получат эти обои при первом входе.
        const string hive = @"HKLM\HT_DEFAULT";
        string ntuser = Path.Combine(mountDir, "Users", "Default", "NTUSER.DAT");
        await _run.RunAsync("reg.exe", $"load \"{hive}\" \"{ntuser}\"", ct);
        try
        {
            string desktop = $"\"{hive}\\Control Panel\\Desktop\"";
            await _run.RunAsync("reg.exe", $"add {desktop} /v Wallpaper /t REG_SZ /d \"{winPath}\" /f", ct);
            await _run.RunAsync("reg.exe", $"add {desktop} /v WallpaperStyle /t REG_SZ /d 10 /f", ct);
            await _run.RunAsync("reg.exe", $"add {desktop} /v TileWallpaper /t REG_SZ /d 0 /f", ct);
        }
        finally
        {
            await _run.RunAsync("reg.exe", $"unload \"{hive}\"", CancellationToken.None, false);
        }
    }

    private static void Validate(BuildProfile p)
    {
        if (string.IsNullOrWhiteSpace(p.SourceIso))
            throw new InvalidOperationException("Выберите ISO с Windows 11 25H2.");
        if (string.IsNullOrWhiteSpace(p.OutputIso) || !p.OutputIso.EndsWith(".iso", StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException("Укажите имя выходного файла (.iso).");
        if (string.IsNullOrWhiteSpace(p.WorkDir))
            throw new InvalidOperationException("Укажите рабочую папку.");
        if (p.FastOobe && string.IsNullOrWhiteSpace(p.LocalAccountName))
            throw new InvalidOperationException("Для быстрой установки укажите имя локального пользователя.");
        if (p.EditionIndex < 1)
            throw new InvalidOperationException("Некорректный индекс редакции.");
    }

    private static bool IsValidFolderName(string name) =>
        !string.IsNullOrWhiteSpace(name) && name.IndexOfAny(Path.GetInvalidFileNameChars()) < 0;

    private void Step(string title)
    {
        _step++;
        _log($"\n[{_step}/{TotalSteps}] {title}");
    }

    private void Ensure(string dir)
    {
        if (Live) Directory.CreateDirectory(dir);
    }

    private void DeleteIfExists(string file)
    {
        if (Live && File.Exists(file)) File.Delete(file);
    }

    private static bool IsAdministrator() =>
        new WindowsPrincipal(WindowsIdentity.GetCurrent()).IsInRole(WindowsBuiltInRole.Administrator);
}
