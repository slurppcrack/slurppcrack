using HellTweaks.Models;

namespace HellTweaks.Core;

public sealed class UnsupportedImageException : Exception
{
    public UnsupportedImageException(string message) : base(message) { }
}

/// <summary>Политика версий: минимум Windows 11 25H2 (сборка 26200).</summary>
public static class VersionPolicy
{
    public const int MinBuild = 26200;
    public const string MinVersionName = "25H2";

    public static bool IsSupported(ImageEdition edition) => edition.Build >= MinBuild;

    public static void Ensure(ImageEdition edition)
    {
        if (edition.Build == 0)
            throw new UnsupportedImageException("Не удалось определить версию образа.");

        if (!IsSupported(edition))
            throw new UnsupportedImageException(
                $"Сборка {edition.Build} не поддерживается. Минимальная версия — Windows 11 {MinVersionName} " +
                $"(сборка {MinBuild}). Версия 24H2 и более ранние в Hell Create Windows недоступны.");
    }
}
