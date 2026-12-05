using System.Text;
using System.Xml;
using System.Xml.Linq;
using HellTweaks.Models;

namespace HellTweaks.Core;

/// <summary>
/// Генерация autounattend.xml, который кладётся в корень ISO.
/// Программа установки читает его сама: язык, регион, диск, OOBE без вопросов
/// и без обязательного входа в аккаунт Microsoft.
/// </summary>
public static class UnattendBuilder
{
    private static readonly XNamespace Ns = "urn:schemas-microsoft-com:unattend";
    private static readonly XNamespace Wcm = "http://schemas.microsoft.com/WMIConfig/2002/State";
    private const string PublicKeyToken = "31bf3856ad364e35";

    public static void Save(BuildProfile profile, string path)
    {
        var settings = new XmlWriterSettings
        {
            Indent = true,
            Encoding = new UTF8Encoding(encoderShouldEmitUTF8Identifier: false),
        };
        using var writer = XmlWriter.Create(path, settings);
        Build(profile).Save(writer);
    }

    public static XDocument Build(BuildProfile p)
    {
        var doc = new XDocument(
            new XElement(Ns + "unattend",
                new XElement(Ns + "settings", new XAttribute("pass", "windowsPE"),
                    Component("Microsoft-Windows-International-Core-WinPE",
                        new XElement(Ns + "SetupUILanguage", E("UILanguage", p.Locale)),
                        E("InputLocale", p.Locale),
                        E("SystemLocale", p.Locale),
                        E("UILanguage", p.Locale),
                        E("UserLocale", p.Locale)),
                    SetupComponent(p)),

                new XElement(Ns + "settings", new XAttribute("pass", "specialize"),
                    Component("Microsoft-Windows-Shell-Setup",
                        E("ComputerName", p.ComputerName),
                        E("TimeZone", p.TimeZone)),
                    Component("Microsoft-Windows-Deployment",
                        new XElement(Ns + "RunSynchronous",
                            SpecializeCommands(p).Select((cmd, i) =>
                                new XElement(Ns + "RunSynchronousCommand",
                                    new XAttribute(Wcm + "action", "add"),
                                    E("Order", (i + 1).ToString()),
                                    E("Path", cmd)))))),

                new XElement(Ns + "settings", new XAttribute("pass", "oobeSystem"),
                    Component("Microsoft-Windows-International-Core",
                        E("InputLocale", p.Locale),
                        E("SystemLocale", p.Locale),
                        E("UILanguage", p.Locale),
                        E("UserLocale", p.Locale)),
                    Component("Microsoft-Windows-Shell-Setup",
                        p.FastOobe ? OobeElement() : null,
                        UserAccounts(p)))));

        return doc;
    }

    private static XElement SetupComponent(BuildProfile p)
    {
        var children = new List<object?>();

        if (p.AutoPartition)
            children.Add(DiskConfiguration());

        var osImage = new XElement(Ns + "OSImage",
            new XElement(Ns + "InstallFrom",
                new XElement(Ns + "MetaData",
                    new XAttribute(Wcm + "action", "add"),
                    E("Key", "/IMAGE/INDEX"),
                    E("Value", p.EditionIndex.ToString()))));
        if (p.AutoPartition)
        {
            osImage.Add(new XElement(Ns + "InstallTo", E("DiskID", "0"), E("PartitionID", "3")));
        }
        children.Add(new XElement(Ns + "ImageInstall", osImage));

        children.Add(new XElement(Ns + "UserData",
            E("AcceptEula", "true"),
            new XElement(Ns + "ProductKey",
                string.IsNullOrWhiteSpace(p.ProductKey) ? null : E("Key", p.ProductKey.Trim()),
                E("WillShowUI", "OnError"))));

        return Component("Microsoft-Windows-Setup", children.ToArray());
    }

    private static XElement DiskConfiguration() =>
        new(Ns + "DiskConfiguration",
            E("WillShowUI", "OnError"),
            new XElement(Ns + "Disk",
                new XAttribute(Wcm + "action", "add"),
                E("DiskID", "0"),
                E("WillWipeDisk", "true"),
                new XElement(Ns + "CreatePartitions",
                    CreatePartition(1, "EFI", "300"),
                    CreatePartition(2, "MSR", "16"),
                    CreatePartition(3, "Primary", null, extend: true)),
                new XElement(Ns + "ModifyPartitions",
                    ModifyPartition(1, 1, "FAT32", "System", null),
                    ModifyPartition(2, 2, null, null, null),
                    ModifyPartition(3, 3, "NTFS", "Windows", "C"))));

    private static XElement CreatePartition(int order, string type, string? size, bool extend = false) =>
        new(Ns + "CreatePartition",
            new XAttribute(Wcm + "action", "add"),
            E("Order", order.ToString()),
            E("Type", type),
            size is null ? null : E("Size", size),
            extend ? E("Extend", "true") : null);

    private static XElement ModifyPartition(int order, int partitionId, string? format, string? label, string? letter) =>
        new(Ns + "ModifyPartition",
            new XAttribute(Wcm + "action", "add"),
            E("Order", order.ToString()),
            E("PartitionID", partitionId.ToString()),
            format is null ? null : E("Format", format),
            label is null ? null : E("Label", label),
            letter is null ? null : E("Letter", letter));

    private static XElement OobeElement() =>
        new(Ns + "OOBE",
            E("HideEULAPage", "true"),
            E("HideOEMRegistrationScreen", "true"),
            E("HideOnlineAccountScreens", "true"),
            E("HideWirelessSetupInOOBE", "true"),
            E("HideLocalAccountScreen", "true"),
            E("ProtectYourPC", "3"),
            E("NetworkLocation", "Work"),
            E("SkipMachineOOBE", "true"),
            E("SkipUserOOBE", "true"));

    private static XElement? UserAccounts(BuildProfile p)
    {
        if (!p.FastOobe || string.IsNullOrWhiteSpace(p.LocalAccountName))
            return null;

        return new XElement(Ns + "UserAccounts",
            new XElement(Ns + "LocalAccounts",
                new XElement(Ns + "LocalAccount",
                    new XAttribute(Wcm + "action", "add"),
                    E("Name", p.LocalAccountName.Trim()),
                    E("DisplayName", p.LocalAccountName.Trim()),
                    E("Group", "Administrators"),
                    new XElement(Ns + "Password",
                        E("Value", ""),
                        E("PlainText", "true")))));
    }

    /// <summary>Команды, которые выполняются в проходе specialize (до OOBE).</summary>
    private static IEnumerable<string> SpecializeCommands(BuildProfile p)
    {
        if (p.FastOobe)
        {
            // Windows 11: пропуск обязательного входа в аккаунт Microsoft
            yield return @"reg add ""HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\OOBE"" /v BypassNRO /t REG_DWORD /d 1 /f";
        }

        if (p.DisableTelemetry)
        {
            yield return @"reg add ""HKLM\SOFTWARE\Policies\Microsoft\Windows\DataCollection"" /v AllowTelemetry /t REG_DWORD /d 0 /f";
            yield return @"reg add ""HKLM\SOFTWARE\Policies\Microsoft\Windows\DataCollection"" /v DoNotShowFeedbackNotifications /t REG_DWORD /d 1 /f";
        }

        if (p.DisableCortanaWeb)
        {
            yield return @"reg add ""HKLM\SOFTWARE\Policies\Microsoft\Windows\Windows Search"" /v AllowCortana /t REG_DWORD /d 0 /f";
            yield return @"reg add ""HKLM\SOFTWARE\Policies\Microsoft\Windows\Windows Search"" /v BingSearchEnabled /t REG_DWORD /d 0 /f";
        }
    }

    private static XElement Component(string name, params object?[] content)
    {
        var el = new XElement(Ns + "component",
            new XAttribute("name", name),
            new XAttribute("processorArchitecture", "amd64"),
            new XAttribute("publicKeyToken", PublicKeyToken),
            new XAttribute("language", "neutral"),
            new XAttribute("versionScope", "nonSxS"));
        el.Add(content);
        return el;
    }

    private static XElement E(string name, string value) => new(Ns + name, value);
}
