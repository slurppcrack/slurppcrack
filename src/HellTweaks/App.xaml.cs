using System.IO;
using System.Windows;

namespace HellTweaks;

public partial class App : Application
{
    private bool _crashReported;

    protected override void OnStartup(StartupEventArgs e)
    {
        // Без этого необработанное исключение просто закрывает окно без сообщения.
        DispatcherUnhandledException += (_, args) =>
        {
            LogCrash(args.Exception);
            // Ошибка может повторяться при каждой перерисовке: показываем только первое окно.
            if (_crashReported)
            {
                args.Handled = true;
                return;
            }
            _crashReported = true;
            MessageBox.Show(
                "Hell Create Windows столкнулась с ошибкой:\n\n" + args.Exception.Message +
                "\n\nПолный текст записан в файл:\n" + CrashLogPath,
                "Hell Create Windows", MessageBoxButton.OK, MessageBoxImage.Error);
            args.Handled = true;
            Shutdown(1);
        };

        base.OnStartup(e);
    }

    public static string CrashLogPath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "HCW", "error.log");

    public static void LogCrash(Exception ex)
    {
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(CrashLogPath)!);
            File.AppendAllText(CrashLogPath, $"{DateTime.Now:yyyy-MM-dd HH:mm:ss}\n{ex}\n\n");
        }
        catch (IOException)
        {
            // Лог не критичен: сообщение всё равно будет показано.
        }
    }
}
