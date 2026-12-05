namespace HellTweaks.Models;

/// <summary>Редакция (индекс) внутри install.wim / install.esd.</summary>
public sealed record ImageEdition(int Index, string Name, int Build, string Description)
{
    public string Display => $"{Name} — сборка {Build}";
}
