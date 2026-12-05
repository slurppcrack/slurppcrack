using System.Diagnostics;

namespace HellTweaks.Core;

/// <summary>Только официальные страницы Microsoft. Образ скачивается пользователем.</summary>
public static class OfficialSources
{
    public const string Windows11DownloadUrl = "https://www.microsoft.com/software-download/windows11";
    public const string ActivationSettingsUri = "ms-settings:activation";

    public static void OpenUri(string uri) =>
        Process.Start(new ProcessStartInfo(uri) { UseShellExecute = true });
}
