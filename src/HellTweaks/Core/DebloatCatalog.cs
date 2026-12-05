namespace HellTweaks.Core;

public enum ComponentKind
{
    /// <summary>Provisioned AppX-пакет (удаляется из образа, для новых пользователей).</summary>
    AppX,
    /// <summary>Windows Capability (Features on Demand).</summary>
    Capability,
    /// <summary>Optional Feature (dism /Disable-Feature).</summary>
    Feature,
}

public sealed record ComponentItem(
    string Id,
    ComponentKind Kind,
    string Title,
    string Description,
    bool Recommended);

/// <summary>Каталог того, что можно вырезать. Рекомендуемые пункты безопасны для игровой сборки.</summary>
public static class DebloatCatalog
{
    public static readonly IReadOnlyList<ComponentItem> All = new ComponentItem[]
    {
        // ---- Приложения (AppX) ----
        new("Microsoft.BingNews", ComponentKind.AppX, "Новости", "Приложение новостей Microsoft.", true),
        new("Microsoft.BingWeather", ComponentKind.AppX, "Погода", "Приложение погоды.", true),
        new("Microsoft.GetHelp", ComponentKind.AppX, "Получить помощь", "Приложение поддержки Microsoft.", true),
        new("Microsoft.Getstarted", ComponentKind.AppX, "Советы", "Приложение «Советы» (Windows Tips).", true),
        new("Microsoft.MicrosoftOfficeHub", ComponentKind.AppX, "Office (реклама)", "Ярлык-реклама Office.", true),
        new("Microsoft.MicrosoftSolitaireCollection", ComponentKind.AppX, "Solitaire", "Пасьянсы.", true),
        new("Microsoft.People", ComponentKind.AppX, "Люди", "Контакты.", true),
        new("Microsoft.PowerAutomateDesktop", ComponentKind.AppX, "Power Automate", "Автоматизация Microsoft.", true),
        new("Microsoft.Todos", ComponentKind.AppX, "Microsoft To Do", "Списки задач.", true),
        new("Microsoft.WindowsAlarms", ComponentKind.AppX, "Часы и будильник", "Будильник и таймеры.", true),
        new("Microsoft.WindowsFeedbackHub", ComponentKind.AppX, "Центр отзывов", "Отправка отзывов в Microsoft.", true),
        new("Microsoft.WindowsMaps", ComponentKind.AppX, "Карты", "Приложение карт.", true),
        new("Microsoft.WindowsSoundRecorder", ComponentKind.AppX, "Запись голоса", "Диктофон.", true),
        new("Microsoft.ZuneMusic", ComponentKind.AppX, "Музыка (Media)", "Приложение «Музыка».", true),
        new("Microsoft.ZuneVideo", ComponentKind.AppX, "Кино и ТВ", "Видеоплеер.", true),
        new("Microsoft.YourPhone", ComponentKind.AppX, "Связь с телефоном", "Phone Link.", true),
        new("Clipchamp.Clipchamp", ComponentKind.AppX, "Clipchamp", "Видеоредактор.", true),
        new("Microsoft.Copilot", ComponentKind.AppX, "Copilot", "Приложение Copilot.", true),
        new("Microsoft.OutlookForWindows", ComponentKind.AppX, "Новый Outlook", "Почтовый клиент Outlook (новый).", true),
        new("MicrosoftTeams", ComponentKind.AppX, "Teams (личный)", "Teams для личного использования.", true),
        new("Microsoft.549981C3F5F10", ComponentKind.AppX, "Cortana", "Приложение Cortana.", true),
        new("Microsoft.Windows.DevHome", ComponentKind.AppX, "Dev Home", "Панель разработчика.", true),
        new("Microsoft.MicrosoftStickyNotes", ComponentKind.AppX, "Заметки", "Заметки Sticky Notes.", false),
        new("Microsoft.WindowsCamera", ComponentKind.AppX, "Камера", "Нужна для веб-камеры.", false),

        // Игровые приложения: по умолчанию НЕ удаляются
        new("Microsoft.GamingApp", ComponentKind.AppX, "Приложение Xbox", "Xbox / Game Pass. Нужно для Game Pass.", false),
        new("Microsoft.XboxGamingOverlay", ComponentKind.AppX, "Xbox Game Bar", "Оверлей и запись игр (Win+G).", false),
        new("Microsoft.Xbox.TCUI", ComponentKind.AppX, "Xbox TCUI", "Компонент интерфейса Xbox.", false),

        // ---- Возможности (Capabilities) ----
        new("App.StepsRecorder~~~~0.0.1.0", ComponentKind.Capability, "Запись действий", "Steps Recorder.", true),
        new("Browser.InternetExplorer~~~~0.0.11.0", ComponentKind.Capability, "Internet Explorer", "Старый IE-режим.", true),
        new("Media.WindowsMediaPlayer~~~~0.0.12.0", ComponentKind.Capability, "Windows Media Player (legacy)", "Старый проигрыватель.", true),
        new("MathRecognizer~~~~0.0.1.0", ComponentKind.Capability, "Math Recognizer", "Распознавание формул.", true),
        new("OneCoreUAP.OneSync~~~~0.0.1.0", ComponentKind.Capability, "OneSync", "Синхронизация почты и контактов.", true),
        new("Microsoft.Windows.WordPad~~~~0.0.1.0", ComponentKind.Capability, "WordPad", "Текстовый редактор WordPad.", false),

        // ---- Функции (Features) ----
        new("SMB1Protocol", ComponentKind.Feature, "SMB 1.0", "Устаревший и небезопасный протокол.", true),
        new("TelnetClient", ComponentKind.Feature, "Telnet-клиент", "Клиент Telnet.", true),
        new("TFTP", ComponentKind.Feature, "TFTP-клиент", "Клиент TFTP.", true),
        new("Printing-XPSServices-Features", ComponentKind.Feature, "XPS Services", "Поддержка XPS-документов.", true),
        new("Recall", ComponentKind.Feature, "Recall", "AI-снимки экрана (если есть в образе).", true),
        new("MediaPlayback", ComponentKind.Feature, "Media Feature Pack", "Нужен для проигрывания медиа в N-редакциях.", false),
    };

    public static ComponentItem? Find(string id) => All.FirstOrDefault(c => c.Id == id);
}
