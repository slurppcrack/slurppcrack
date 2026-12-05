using System.Text.RegularExpressions;
using HellTweaks.Models;

namespace HellTweaks.Core;

/// <summary>Разбор вывода `dism /Get-WimInfo`. Поддерживаются английские и русские подписи.</summary>
public static class WimInfoParser
{
    private static readonly Regex IndexRe = new(@"^\s*(?:Index|Индекс)\s*:\s*(\d+)", RegexOptions.Multiline | RegexOptions.IgnoreCase);
    private static readonly Regex VersionRe = new(@"^\s*(?:Version|Версия)\s*:\s*10\.0\.(\d+)", RegexOptions.Multiline | RegexOptions.IgnoreCase);

    public static IReadOnlyList<ImageEdition> Parse(string text)
    {
        var result = new List<ImageEdition>();
        var matches = IndexRe.Matches(text);

        for (int i = 0; i < matches.Count; i++)
        {
            int start = matches[i].Index;
            int end = i + 1 < matches.Count ? matches[i + 1].Index : text.Length;
            string block = text.Substring(start, end - start);

            int index = int.Parse(matches[i].Groups[1].Value);
            string name = Field(block, "Name|Имя") ?? "Unknown";
            string description = Field(block, "Description|Описание") ?? "";

            int build = 0;
            var v = VersionRe.Match(block);
            if (v.Success) build = int.Parse(v.Groups[1].Value);

            result.Add(new ImageEdition(index, name, build, description));
        }

        return result;
    }

    private static string? Field(string block, string labelPattern)
    {
        var m = Regex.Match(block, $@"^\s*(?:{labelPattern})\s*:\s*(.+?)\s*$", RegexOptions.Multiline);
        return m.Success ? m.Groups[1].Value : null;
    }
}
