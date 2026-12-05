using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Imaging;
using HellTweaks.Core;
using HellTweaks.Models;
using Microsoft.Win32;

namespace HellTweaks;

public partial class MainWindow : Window
{
    private BuildProfile _profile = new();
    private List<SelectableComponent> _components = new();
    private Dictionary<string, UIElement> _pages = new();
    private CancellationTokenSource? _cts;

    public MainWindow()
    {
        InitializeComponent();
    }

    // ================= Жизненный цикл =================

    private void Window_Loaded(object sender, RoutedEventArgs e)
    {
        _pages = new Dictionary<string, UIElement>
        {
            ["Source"] = PageSource,
            ["Components"] = PageComponents,
            ["Install"] = PageInstall,
            ["Customize"] = PageCustomize,
            ["Activation"] = PageActivation,
            ["Build"] = PageBuild,
        };

        try
        {
            _profile = ProfileStore.Load();
            SyncToUi(_profile);
            NavSource.IsChecked = true;
        }
        catch (Exception ex)
        {
            App.LogCrash(ex);
            ShowError("Ошибка при запуске: " + ex.Message);
        }
    }

    private void Window_Closing(object sender, System.ComponentModel.CancelEventArgs e)
    {
        if (_cts is not null)
        {
            var answer = MessageBox.Show(this,
                "Сборка ещё выполняется. Прервать и закрыть программу?",
                "Hell Create Windows", MessageBoxButton.YesNo, MessageBoxImage.Warning);
            if (answer != MessageBoxResult.Yes)
            {
                e.Cancel = true;
                return;
            }
            _cts.Cancel();
        }

        try
        {
            CollectProfile();
            ProfileStore.Save(_profile);
        }
        catch (IOException)
        {
            // Настройки не критичны для закрытия программы.
        }
    }

    // ================= Навигация =================

    private void Nav_Checked(object sender, RoutedEventArgs e)
    {
        if (sender is not RadioButton rb || rb.Tag is not string tag || _pages.Count == 0)
            return;

        foreach (var (key, page) in _pages)
            page.Visibility = key == tag ? Visibility.Visible : Visibility.Collapsed;
    }

    // ================= Синхронизация профиля и UI =================

    private void SyncToUi(BuildProfile p)
    {
        IsoBox.Text = p.SourceIso;
        WorkBox.Text = p.WorkDir;
        OutputBox.Text = p.OutputIso;

        ChkFastOobe.IsChecked = p.FastOobe;
        ChkTelemetry.IsChecked = p.DisableTelemetry;
        ChkCortana.IsChecked = p.DisableCortanaWeb;
        ChkAutoPart.IsChecked = p.AutoPartition;
        AccountBox.Text = p.LocalAccountName;
        ComputerBox.Text = p.ComputerName;

        WallpaperBox.Text = p.WallpaperPath;
        FoldersBox.Text = string.Join(Environment.NewLine, p.Folders);

        RbMax.IsChecked = p.Compression == CompressionMode.Max;
        RbRecovery.IsChecked = p.Compression != CompressionMode.Max;
        ChkCleanup.IsChecked = p.CleanupWinSxS;

        _components = DebloatCatalog.All
            .Select(c => new SelectableComponent(c,
                p.ComponentsConfigured ? p.RemovedComponentIds.Contains(c.Id) : c.Recommended))
            .ToList();
        ComponentsList.ItemsSource = _components;
    }

    private void CollectProfile()
    {
        _profile.SourceIso = IsoBox.Text.Trim();
        _profile.WorkDir = WorkBox.Text.Trim();
        _profile.OutputIso = OutputBox.Text.Trim();
        if (EditionList.SelectedItem is ImageEdition edition)
            _profile.EditionIndex = edition.Index;

        _profile.RemovedComponentIds = _components.Where(c => c.IsSelected).Select(c => c.Item.Id).ToList();
        _profile.ComponentsConfigured = true;

        _profile.FastOobe = ChkFastOobe.IsChecked == true;
        _profile.DisableTelemetry = ChkTelemetry.IsChecked == true;
        _profile.DisableCortanaWeb = ChkCortana.IsChecked == true;
        _profile.AutoPartition = ChkAutoPart.IsChecked == true;
        _profile.LocalAccountName = AccountBox.Text.Trim();
        _profile.ComputerName = string.IsNullOrWhiteSpace(ComputerBox.Text) ? "*" : ComputerBox.Text.Trim();

        _profile.WallpaperPath = WallpaperBox.Text.Trim();
        _profile.Folders = FoldersBox.Text
            .Split(new[] { '\r', '\n', ',' }, StringSplitOptions.RemoveEmptyEntries)
            .Select(s => s.Trim())
            .Where(s => s.Length > 0)
            .Distinct(StringComparer.OrdinalIgnoreCase)
            .ToList();

        _profile.Compression = RbMax.IsChecked == true ? CompressionMode.Max : CompressionMode.Recovery;
        _profile.CleanupWinSxS = ChkCleanup.IsChecked == true;

        // Ключ берётся из поля, но в профиль на диск не попадает (см. [JsonIgnore]).
        _profile.ProductKey = KeyBox.Text.Trim();
    }

    // ================= Страница 1: образ =================

    private void BrowseIso_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new OpenFileDialog
        {
            Title = "Выберите ISO с Windows 11 25H2+",
            Filter = "ISO-образ (*.iso)|*.iso|Все файлы (*.*)|*.*",
        };
        if (dlg.ShowDialog(this) == true)
            IsoBox.Text = dlg.FileName;
    }

    private async void Inspect_Click(object sender, RoutedEventArgs e)
    {
        CollectProfile();
        if (string.IsNullOrWhiteSpace(_profile.SourceIso) || !File.Exists(_profile.SourceIso))
        {
            ShowError("Выберите существующий ISO-файл.");
            return;
        }

        SetBusy(true);
        try
        {
            var editions = await new IsoService(new CommandRunner(false, Log)).InspectAsync(_profile.SourceIso);

            if (editions.Count == 0)
            {
                ShowError("В образе не найдено редакций.");
                return;
            }

            var supported = editions.Where(VersionPolicy.IsSupported).ToList();
            if (supported.Count == 0)
            {
                EditionList.ItemsSource = null;
                ShowError($"Этот образ — сборка {editions[0].Build}. Hell Create Windows работает только с Windows 11 " +
                          $"{VersionPolicy.MinVersionName} (сборка {VersionPolicy.MinBuild}) и новее. " +
                          "Скачайте актуальный образ с официального сайта Microsoft.");
                return;
            }

            EditionList.ItemsSource = supported;
            EditionList.SelectedItem = supported.FirstOrDefault(x => x.Index == _profile.EditionIndex) ?? supported[0];
            Log($"Найдено редакций: {supported.Count}");
        }
        catch (Exception ex)
        {
            ShowError(ex.Message);
        }
        finally
        {
            SetBusy(false);
        }
    }

    private async void DownloadWindows_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            DownloadBar.Visibility = Visibility.Visible;
            DownloadBar.Value = 0;
            StatusText.Text = "Скачивание Media Creation Tool…";

            var progress = new Progress<double>(v => DownloadBar.Value = v);
            string toolPath = await MediaCreationTool.DownloadAsync(progress, CancellationToken.None);

            StatusText.Text = "Запуск Media Creation Tool…";
            DateTime started = DateTime.Now;
            await MediaCreationTool.RunAsync(toolPath, CancellationToken.None);

            string? iso = MediaCreationTool.FindRecentIso(started);
            if (iso is not null)
            {
                IsoBox.Text = iso;
                StatusText.Text = "Найден ISO: " + Path.GetFileName(iso);
            }
            else
            {
                StatusText.Text = "ISO не найден в «Загрузки» или на рабочем столе. Выберите файл вручную.";
            }
        }
        catch (Exception ex)
        {
            ShowError("Загрузка не выполнена: " + ex.Message);
        }
        finally
        {
            DownloadBar.Visibility = Visibility.Collapsed;
        }
    }

    private void Download_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            OfficialSources.OpenUri(OfficialSources.Windows11DownloadUrl);
        }
        catch (Exception ex)
        {
            ShowError("Не удалось открыть браузер: " + ex.Message);
        }
    }

    // ================= Страница 2: компоненты =================

    private void SelectRecommended_Click(object sender, RoutedEventArgs e)
    {
        foreach (var c in _components) c.IsSelected = c.Item.Recommended;
        ComponentsList.Items.Refresh();
    }

    private void SelectNone_Click(object sender, RoutedEventArgs e)
    {
        foreach (var c in _components) c.IsSelected = false;
        ComponentsList.Items.Refresh();
    }

    private void SelectAll_Click(object sender, RoutedEventArgs e)
    {
        foreach (var c in _components) c.IsSelected = true;
        ComponentsList.Items.Refresh();
    }

    // ================= Страница 4: кастомизация =================

    private void BrowseWallpaper_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new OpenFileDialog
        {
            Title = "Обои рабочего стола",
            Filter = "Изображения (*.jpg;*.jpeg;*.png;*.bmp)|*.jpg;*.jpeg;*.png;*.bmp",
        };
        if (dlg.ShowDialog(this) == true)
            WallpaperBox.Text = dlg.FileName;
    }

    private void WallpaperBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        string path = WallpaperBox.Text.Trim();
        if (!File.Exists(path))
        {
            WallpaperPreview.Source = null;
            WallpaperPlaceholder.Visibility = Visibility.Visible;
            return;
        }

        try
        {
            var bmp = new BitmapImage();
            bmp.BeginInit();
            bmp.CacheOption = BitmapCacheOption.OnLoad;
            bmp.UriSource = new Uri(path, UriKind.Absolute);
            bmp.EndInit();
            WallpaperPreview.Source = bmp;
            WallpaperPlaceholder.Visibility = Visibility.Collapsed;
        }
        catch (Exception)
        {
            WallpaperPreview.Source = null;
            WallpaperPlaceholder.Visibility = Visibility.Visible;
        }
    }

    // ================= Страница 5: активация =================

    private void OpenActivation_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            OfficialSources.OpenUri(OfficialSources.ActivationSettingsUri);
        }
        catch (Exception ex)
        {
            ShowError("Не удалось открыть параметры активации: " + ex.Message);
        }
    }

    // ================= Страница 6: сборка =================

    private async void StartBuild_Click(object sender, RoutedEventArgs e)
    {
        CollectProfile();
        try
        {
            ProfileStore.Save(_profile);
        }
        catch (IOException ex)
        {
            Log("Не удалось сохранить профиль: " + ex.Message);
        }

        bool dryRun = ChkDryRun.IsChecked == true;
        if (!dryRun)
        {
            var answer = MessageBox.Show(this,
                "Сборка изменит только рабочую копию образа и создаст новый ISO.\n" +
                "Исходный ISO не изменяется. Продолжить?",
                "Hell Create Windows", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (answer != MessageBoxResult.Yes)
                return;
        }

        LogBox.Clear();
        _cts = new CancellationTokenSource();
        SetBusy(true);

        try
        {
            var runner = new CommandRunner(dryRun, Log);
            var pipeline = new BuildPipeline(runner, Log);
            await pipeline.RunAsync(_profile, _cts.Token);

            MessageBox.Show(this,
                dryRun ? "Тестовый прогон завершён. Ничего не изменено." : $"Сборка готова:\n{_profile.OutputIso}",
                "Hell Create Windows", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (OperationCanceledException)
        {
            Log("Сборка отменена.");
        }
        catch (Exception ex)
        {
            Log("ОШИБКА: " + ex.Message);
            ShowError(ex.Message);
        }
        finally
        {
            SetBusy(false);
            _cts?.Dispose();
            _cts = null;
        }
    }

    private void Cancel_Click(object sender, RoutedEventArgs e)
    {
        _cts?.Cancel();
        Log("Остановка...");
    }

    // ================= Вспомогательное =================

    private void Log(string line)
    {
        Dispatcher.InvokeAsync(() =>
        {
            LogBox.AppendText(line + Environment.NewLine);
            LogBox.ScrollToEnd();
            if (!string.IsNullOrWhiteSpace(line))
                StatusText.Text = line.Length > 90 ? line[..90] + "…" : line;
        });
    }

    private void SetBusy(bool busy)
    {
        StartButton.IsEnabled = !busy;
        CancelButton.IsEnabled = busy;
        BusyBar.Visibility = busy ? Visibility.Visible : Visibility.Collapsed;
        BusyBar.IsIndeterminate = busy;
    }

    private void ShowError(string message)
    {
        Log("ОШИБКА: " + message);
        MessageBox.Show(this, message, "Hell Create Windows", MessageBoxButton.OK, MessageBoxImage.Error);
    }
}
