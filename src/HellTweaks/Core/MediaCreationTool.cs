using System.Diagnostics;
using System.IO;

namespace HellTweaks.Core;

/// <summary>
/// Официальный Media Creation Tool от Microsoft: он скачивает ISO с серверов Microsoft.
/// Программа скачивает инструмент по официальной ссылке, проверяет подпись Microsoft
/// и запускает его. Выбор языка, редакции и сохранение ISO делает пользователь в самом MCT.
/// </summary>
public static class MediaCreationTool
{
    public const string DownloadUrl = "https://go.microsoft.com/fwlink/?linkid=2156295";

    public static string ToolPath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "HCW", "tools", "MediaCreationToolW11.exe");

    public static async Task<string> DownloadAsync(IProgress<double>? progress, CancellationToken ct)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(ToolPath)!);
        string partPath = ToolPath + ".part";

        using var http = new HttpClient();
        http.DefaultRequestHeaders.UserAgent.ParseAdd("HellCreateWindows/0.2");

        using var response = await http.GetAsync(DownloadUrl, HttpCompletionOption.ResponseHeadersRead, ct);
        response.EnsureSuccessStatusCode();

        long total = response.Content.Headers.ContentLength ?? -1;
        await using (var source = await response.Content.ReadAsStreamAsync(ct))
        await using (var target = File.Create(partPath))
        {
            var buffer = new byte[81920];
            long read = 0;
            int n;
            while ((n = await source.ReadAsync(buffer.AsMemory(0, buffer.Length), ct)) > 0)
            {
                await target.WriteAsync(buffer.AsMemory(0, n), ct);
                read += n;
                if (total > 0) progress?.Report(read * 100.0 / total);
            }
        }

        File.Move(partPath, ToolPath, overwrite: true);

        if (!await IsMicrosoftSignedAsync(ToolPath, ct))
        {
            File.Delete(ToolPath);
            throw new InvalidOperationException(
                "Скачанный файл не имеет подписи Microsoft. Он удалён, запуск отменён.");
        }

        return ToolPath;
    }

    /// <summary>Запускает MCT и ждёт, пока пользователь закроет его.</summary>
    public static async Task RunAsync(string toolPath, CancellationToken ct)
    {
        using var process = Process.Start(new ProcessStartInfo(toolPath) { UseShellExecute = true })
            ?? throw new InvalidOperationException("Не удалось запустить Media Creation Tool.");
        await process.WaitForExitAsync(ct);
    }

    /// <summary>Ищет самый новый ISO в типичных папках, созданный после <paramref name="since"/>.</summary>
    public static string? FindRecentIso(DateTime since)
    {
        string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        string[] folders =
        {
            Path.Combine(home, "Downloads"),
            Environment.GetFolderPath(Environment.SpecialFolder.Desktop),
            Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
        };

        var threshold = since.AddMinutes(-5);
        return folders
            .Where(Directory.Exists)
            .SelectMany(f => Directory.EnumerateFiles(f, "*.iso", SearchOption.TopDirectoryOnly))
            .Select(path => new FileInfo(path))
            .Where(fi => fi.LastWriteTime >= threshold)
            .OrderByDescending(fi => fi.LastWriteTime)
            .Select(fi => fi.FullName)
            .FirstOrDefault();
    }

    private static async Task<bool> IsMicrosoftSignedAsync(string path, CancellationToken ct)
    {
        string escaped = path.Replace("'", "''");
        string script =
            "$s = Get-AuthenticodeSignature -LiteralPath '" + escaped + "'; " +
            "if ($s.Status -eq 'Valid' -and $s.SignerCertificate.Subject -like '*Microsoft Corporation*') { 'OK' } else { 'FAIL' }";

        var psi = new ProcessStartInfo("powershell.exe",
            "-NoProfile -ExecutionPolicy Bypass -Command \"" + script + "\"")
        {
            RedirectStandardOutput = true,
            UseShellExecute = false,
            CreateNoWindow = true,
        };

        using var process = Process.Start(psi)
            ?? throw new InvalidOperationException("Не удалось проверить подпись файла.");
        string output = await process.StandardOutput.ReadToEndAsync(ct);
        await process.WaitForExitAsync(ct);
        return output.Trim() == "OK";
    }
}
