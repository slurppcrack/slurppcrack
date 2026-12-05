using System.IO;
using System.Text.Json;
using HellTweaks.Models;

namespace HellTweaks.Core;

public static class ProfileStore
{
    public static string ProfilePath => Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
        "HellTweaks",
        "profile.json");

    public static BuildProfile Load()
    {
        try
        {
            if (File.Exists(ProfilePath))
                return JsonSerializer.Deserialize<BuildProfile>(File.ReadAllText(ProfilePath)) ?? new BuildProfile();
        }
        catch (JsonException)
        {
            // Повреждённый профиль — начинаем с настроек по умолчанию.
        }
        catch (IOException)
        {
        }
        return new BuildProfile();
    }

    public static void Save(BuildProfile profile)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(ProfilePath)!);
        File.WriteAllText(ProfilePath, JsonSerializer.Serialize(profile, new JsonSerializerOptions { WriteIndented = true }));
    }
}
