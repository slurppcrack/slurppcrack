using System.IO;
using System.Diagnostics;
using System.Globalization;
using System.Text;

namespace HellTweaks.Core;

public sealed record CommandResult(int ExitCode, IReadOnlyList<string> Output);

public sealed class CommandFailedException : Exception
{
    public CommandFailedException(string message, int exitCode) : base(message)
    {
        ExitCode = exitCode;
    }

    public int ExitCode { get; }
}

/// <summary>
/// Запуск внешних утилит (dism, robocopy, reg, oscdimg, powershell) с построчным логом.
/// В режиме DryRun ничего не запускается — только печатается план команд.
/// </summary>
public sealed class CommandRunner
{
    private readonly Action<string> _log;

    static CommandRunner()
    {
        // DISM и reg пишут в OEM-кодировке консоли (866 для русской системы).
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
    }

    public CommandRunner(bool dryRun, Action<string> log)
    {
        DryRun = dryRun;
        _log = log;
    }

    public bool DryRun { get; }

    /// <param name="throwOnError">Если false, ненулевой код лишь логируется как предупреждение.</param>
    /// <param name="okExitCodes">Коды, которые считаются успехом (например, для robocopy).</param>
    public async Task<CommandResult> RunAsync(
        string fileName,
        string arguments,
        CancellationToken ct = default,
        bool throwOnError = true,
        params int[] okExitCodes)
    {
        _log($"> {Path.GetFileName(fileName)} {arguments}");
        if (DryRun)
            return new CommandResult(0, Array.Empty<string>());

        var encoding = Encoding.GetEncoding(CultureInfo.CurrentCulture.TextInfo.OEMCodePage);
        var psi = new ProcessStartInfo
        {
            FileName = fileName,
            Arguments = arguments,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = encoding,
            StandardErrorEncoding = encoding,
        };

        using var process = Process.Start(psi)
            ?? throw new InvalidOperationException($"Не удалось запустить {fileName}.");

        using var cancelReg = ct.Register(() =>
        {
            try
            {
                if (!process.HasExited) process.Kill(entireProcessTree: true);
            }
            catch (InvalidOperationException) { }
        });

        var lines = new List<string>();
        await Task.WhenAll(
            ReadLinesAsync(process.StandardOutput, lines),
            ReadLinesAsync(process.StandardError, lines));
        await process.WaitForExitAsync(CancellationToken.None);

        ct.ThrowIfCancellationRequested();

        int code = process.ExitCode;
        bool ok = okExitCodes.Length > 0 ? okExitCodes.Contains(code) : code == 0;
        if (!ok)
        {
            string msg = $"{Path.GetFileName(fileName)} завершился с кодом {code}.";
            if (throwOnError)
                throw new CommandFailedException(msg, code);
            _log("  предупреждение: " + msg);
        }

        return new CommandResult(code, lines);
    }

    private async Task ReadLinesAsync(StreamReader reader, List<string> sink)
    {
        string? line;
        while ((line = await reader.ReadLineAsync()) is not null)
        {
            lock (sink) sink.Add(line);
            _log(line);
        }
    }
}
