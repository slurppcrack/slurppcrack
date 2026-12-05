using System.Text.Json.Serialization;

namespace HellTweaks.Models;

public enum CompressionMode
{
    /// <summary>install.esd (LZMS) — минимальный размер, дольше сборка.</summary>
    Recovery,
    /// <summary>install.wim (LZX) — больше размер, быстрее установка.</summary>
    Max,
}

/// <summary>Все настройки одной сборки. Сохраняется в %APPDATA%\HellTweaks\profile.json.</summary>
public sealed class BuildProfile
{
    // Источник и пути
    public string SourceIso { get; set; } = "";
    public string WorkDir { get; set; } = System.IO.Path.Combine(
        System.Environment.GetFolderPath(System.Environment.SpecialFolder.LocalApplicationData),
        "HellTweaks", "work");
    public string OutputIso { get; set; } = System.IO.Path.Combine(
        System.Environment.GetFolderPath(System.Environment.SpecialFolder.Desktop),
        "HellTweaks_Custom.iso");
    public int EditionIndex { get; set; } = 1;

    // Удаление компонентов (Id из DebloatCatalog)
    public List<string> RemovedComponentIds { get; set; } = new();
    public bool ComponentsConfigured { get; set; }

    // Быстрая установка (OOBE без сбора данных)
    public bool FastOobe { get; set; } = true;
    public bool DisableTelemetry { get; set; } = true;
    public bool DisableCortanaWeb { get; set; } = true;
    public bool AutoPartition { get; set; }
    public string LocalAccountName { get; set; } = "User";
    public string ComputerName { get; set; } = "*";
    public string TimeZone { get; set; } = "Russian Standard Time";
    public string Locale { get; set; } = "ru-RU";

    // Кастомизация
    public string WallpaperPath { get; set; } = "";
    public List<string> Folders { get; set; } = new() { "Games", "Tools" };

    // Сжатие
    public CompressionMode Compression { get; set; } = CompressionMode.Recovery;
    public bool CleanupWinSxS { get; set; } = true;

    /// <summary>Ключ продукта вводит сам пользователь. Намеренно НЕ сохраняется на диск.</summary>
    [JsonIgnore]
    public string ProductKey { get; set; } = "";
}
