using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using System.Xml;

sealed class CacheProgress
{
    const string Loading = "Loading";
    const string Graphics = "Preparing Graphics";
    public string Title = Loading, Detail = "Starting Unreal Engine";
    public int Done, Total;
    public bool Finished, Failed, LaunchingGame;

    readonly HashSet<string> packages = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    int batch, packageCount;
    enum Batch { None, Assets, Shaders, Pipelines }
    Batch waitingFor;

    public void Stage(string title, string detail, int done = 0, int total = 0)
    {
        Title = title;
        Detail = detail;
        Done = done;
        Total = total;
    }

    public void Read(string line)
    {
        if (LaunchingGame)
        {
            // The autogen header check also runs on a warm cache. Only explicit
            // compile events indicate work, and the launch log has no live total.
            if ((line.Contains("Missing cached shadermap") && line.Contains(", compiling.")) ||
                line.Contains("Compiling global shaders") || line.Contains("recompiling all global shaders") ||
                line.Contains("Recompiling global shaders"))
                Stage(Graphics, "Compiling shaders");
            else if (line.Contains("FShaderPipelineCache starting pipeline cache") &&
                Regex.IsMatch(line, @"enqueued [1-9]\d* tasks for precompile"))
                Stage(Graphics, "Preparing graphics pipelines");
            else if (line.Contains("LogLoad: LoadMap:") || line.Contains(" to LoadMap(") ||
                line.Contains("Game Engine Initialized.") || line.Contains("FinishAllCompilation ") ||
                (line.Contains("ShaderPipelineCache") && (line.Contains("precompile complete.") ||
                    line.Contains("Finished, no jobs remaining.") || line.Contains(" completed "))))
                Stage(Loading, "Entering Fellwater");
            if (line.Contains("Engine is initialized. Leaving FEngineLoop::Init")) Finished = true;
            return;
        }
        if (line.Contains("Building Assets For WindowsEditor"))
            Stage(Loading, "Opening the local cache");
        if (waitingFor == Batch.Shaders && line.Contains("FellCache: "))
        {
            Match jobs = Regex.Match(line, @"FellCache: (\d+) shader jobs remaining");
            if (jobs.Success) ShowBatch(int.Parse(jobs.Groups[1].Value));
            return;
        }
        const string marker = "LogDerivedDataCacheCommandlet: Display: ";
        int offset = line.IndexOf(marker, StringComparison.Ordinal);
        if (offset < 0) return;
        string text = line.Substring(offset + marker.Length).Trim();

        // The total excludes engine dependencies, so count project packages only.
        Match count = Regex.Match(text, @"^(\d+) packages to load from command line");
        if (count.Success)
        {
            packageCount = int.Parse(count.Groups[1].Value);
            Stage(Loading, "Reading maps and materials", 0, packageCount);
        }
        else if (text.StartsWith("Processing /Game/"))
        {
            packages.Add(text.Substring("Processing ".Length));
            if (waitingFor == Batch.None)
            {
                int done = packages.Count;
                if (done <= packageCount)
                    Stage(Loading, string.Format("{0} of {1} project packages", done, packageCount), done, packageCount);
                else
                    Stage(Loading, string.Format("{0} project packages", done));
            }
        }
        else if (text.StartsWith("Waiting for "))
        {
            Match pending = Regex.Match(text, @"^Waiting for (\d+) (.+) to finish");
            if (!pending.Success) return;
            int left = int.Parse(pending.Groups[1].Value);
            // UE can enqueue several batches. A later batch is not a regression.
            if (waitingFor == Batch.None)
            {
                string kind = pending.Groups[2].Value;
                waitingFor = Regex.IsMatch(kind, "PSO|pipeline", RegexOptions.IgnoreCase) ? Batch.Pipelines :
                    Regex.IsMatch(kind, "shader|шейдер", RegexOptions.IgnoreCase) ? Batch.Shaders : Batch.Assets;
                ++batch;
                Done = 0;
                Total = left;
            }
            ShowBatch(left);
        }
        else if (text.StartsWith("Done waiting for "))
        {
            waitingFor = Batch.None;
            Stage(Loading, "Checking for remaining work");
        }
        else if (text.StartsWith("BeginCacheTime="))
            Stage(Loading, "Saving the cache");
    }

    void ShowBatch(int left)
    {
        string title = waitingFor != Batch.Assets && left > 0 ? Graphics : Loading;
        string units = waitingFor == Batch.Shaders ? "shaders" : waitingFor == Batch.Pipelines ? "pipelines" : "assets";
        // A growing queue invalidates the initial total for the rest of this batch.
        if (Total == 0 || left > Total - Done)
        {
            Stage(title, string.Format(CultureInfo.InvariantCulture, "Batch {0}   ·   {1:N0} {2} remaining",
                batch, left, units));
            return;
        }
        Stage(title,
            string.Format(CultureInfo.InvariantCulture, "Batch {0}   ·   {1:N0} of {2:N0} {3}",
                batch, Total - left, Total, units), Total - left, Total);
    }

    public void Verify(int exitCode, string log)
    {
        string config = File.ReadAllText(@"Config\DefaultGame.ini");
        foreach (Match map in Regex.Matches(config, @"(?m)^\+MapsToCook=\(FilePath=""([^""]+)"""))
            if (!packages.Contains(map.Groups[1].Value))
                throw new InvalidDataException("A map was not prepared. Check PrepareGameCache.log.");
        if (exitCode != 0 || !log.Contains("LogDerivedDataCacheCommandlet: Display: BeginCacheTime=") ||
            Regex.IsMatch(log, "Timed out for|Failed to compile Material", RegexOptions.IgnoreCase))
            throw new InvalidDataException("Check Saved/Logs/PrepareGameCache.log for details.");
        Finished = true;
        Stage("Ready to play", "Fellwater’s shaders and assets are ready.", 1, 1);
    }
}

sealed class CacheView : FrameworkElement
{
    public readonly CacheProgress Progress = new CacheProgress();
    readonly Stopwatch clock = Stopwatch.StartNew();
    readonly Brush gold = new SolidColorBrush(Color.FromRgb(244, 206, 153));
    readonly Brush ivory = new SolidColorBrush(Color.FromRgb(255, 249, 229));
    readonly Brush red = new SolidColorBrush(Color.FromRgb(146, 49, 25));
    readonly BitmapImage forest = Picture("Views/Blackwater", 1040);
    readonly ImageBrush egrets = new ImageBrush(Picture("Canvas/Egrets", 330));
    readonly ImageBrush star = new ImageBrush(Picture("Canvas/Star", 96));
    readonly ImageBrush wash = new ImageBrush(Picture("Canvas/Wash", 540));
    readonly DrawingImage logo = Logo();
    readonly Typeface caps = Face("Alegreya SC", FontStyles.Normal);
    readonly Typeface italic = Face("Alegreya", FontStyles.Italic);
    readonly Typeface book = Face("Alegreya", FontStyles.Normal);

    readonly Brush night = new SolidColorBrush(Color.FromRgb(10, 16, 18));
    readonly Brush caption = new SolidColorBrush(Color.FromRgb(239, 228, 207));
    readonly Brush track = new SolidColorBrush(Color.FromRgb(80, 72, 59));
    readonly CroppedBitmap island;
    readonly CroppedBitmap[] reflections;
    public const int FrameMilliseconds = 40;

    public CacheView(bool play)
    {
        Width = 1040;
        Height = 585;
        Progress.LaunchingGame = play;
        if (!play || !File.Exists(@"Content\Interface\Canvas\Loading.png")) return;

        // Share the game's atlas. Only the water changes between frames.
        var atlas = Picture("Canvas/Loading", 0);
        if (atlas.PixelWidth != 1800 || atlas.PixelHeight != 1552) return;
        RenderOptions.SetBitmapScalingMode(this, BitmapScalingMode.HighQuality);
        // Leave the caption area below the island to WPF, including with legacy atlases.
        island = new CroppedBitmap(atlas, new Int32Rect(0, 0, 640, 290));
        reflections = new CroppedBitmap[90];
        for (int i = 0; i < reflections.Length; ++i)
            reflections[i] = new CroppedBitmap(atlas, new Int32Rect(i % 5 * 360, 400 + i / 5 * 64, 360, 64));
    }

    static BitmapImage Picture(string name, int width)
    {
        var image = new BitmapImage();
        image.BeginInit();
        image.UriSource = new Uri(Path.GetFullPath("Content/Interface/" + name + ".png"));
        image.DecodePixelWidth = width;
        image.CacheOption = BitmapCacheOption.OnLoad;
        image.EndInit();
        return image;
    }

    static Typeface Face(string family, FontStyle style)
    {
        var dir = new Uri(Path.GetFullPath(@"Content\MenuFonts\Alegreya\"));
        return new Typeface(new FontFamily(dir, "./#" + family), style, FontWeights.Medium, FontStretches.Normal);
    }

    static DrawingImage Logo()
    {
        var svg = new XmlDocument();
        svg.Load(@"Content\Interface\Fellwater.svg");
        var mark = new DrawingGroup();
        var pearl = new LinearGradientBrush { EndPoint = new Point(0, 1) };
        foreach (XmlElement stop in svg.GetElementsByTagName("stop"))
            pearl.GradientStops.Add(new GradientStop((Color)ColorConverter.ConvertFromString(stop.GetAttribute("stop-color")),
                double.Parse(stop.GetAttribute("offset"), CultureInfo.InvariantCulture)));
        using (var dc = mark.Open())
            foreach (XmlElement path in svg.GetElementsByTagName("path"))
                dc.DrawGeometry(pearl, null, Geometry.Parse(path.GetAttribute("d")));
        return new DrawingImage(mark);
    }

    static void Stamp(DrawingContext dc, ImageBrush mask, Brush color, Rect rect)
    {
        dc.PushOpacityMask(mask);
        dc.DrawRectangle(color, null, rect);
        dc.Pop();
    }

    static void Label(DrawingContext dc, string text, Typeface face, Brush brush, double size, double y)
    {
        var label = new FormattedText(text, CultureInfo.GetCultureInfo("en-US"), FlowDirection.LeftToRight,
            face, size, brush, 1.0) { MaxTextWidth = 940, TextAlignment = TextAlignment.Center };
        dc.DrawText(label, new Point(50, y - label.Height / 2));
    }

    protected override void OnRender(DrawingContext dc)
    {
        Rect bounds = new Rect(0, 0, Width, Height);
        double pulse = 0.5 - 0.5 * Math.Cos(clock.Elapsed.TotalSeconds * Math.PI / 1.6);
        if (island != null && !Progress.Failed)
        {
            int frame = (int)(clock.ElapsedMilliseconds / FrameMilliseconds % reflections.Length);
            double scale = Width / 2560;
            dc.DrawRectangle(night, null, bounds);
            dc.DrawImage(island, new Rect(960 * scale, 520 * scale, 640 * scale, 290 * scale));
            dc.DrawImage(reflections[frame], new Rect(1100 * scale, 738 * scale, 360 * scale, 64 * scale));
            Label(dc, Progress.Title, caps, caption, 46 * scale, 851 * scale);
            const double segment = 360 * 0.24;
            dc.DrawRectangle(track, null, new Rect(1100 * scale, 904 * scale, 360 * scale, 4 * scale));
            dc.DrawRectangle(gold, null, new Rect((1100 + pulse * (360 - segment)) * scale,
                904 * scale, segment * scale, 4 * scale));
            return;
        }
        dc.DrawImage(forest, bounds);
        dc.DrawRectangle(new LinearGradientBrush(Color.FromArgb(144, 9, 15, 17), Color.FromArgb(248, 9, 15, 17), 90), null, bounds);
        Stamp(dc, egrets, gold, new Rect(438, 39, 164, 86));
        dc.DrawImage(logo, new Rect(332, 136, 376, 77));
        Label(dc, Progress.Title, caps, ivory, 39, 292);
        Label(dc, Progress.Detail, italic, gold, 23, 340);

        bool known = Progress.Total > 0;
        double fraction = known ? Math.Min(1, (double)Progress.Done / Progress.Total) : pulse;
        if (!Progress.Failed)
        {
            dc.PushOpacity(0.32);
            dc.DrawRectangle(gold, null, new Rect(200, 396, 640, 2));
            dc.Pop();
            if (known) dc.DrawRectangle(gold, null, new Rect(200, 395, 640 * fraction, 4));
            dc.PushOpacity(Progress.Finished ? 1 : 0.65 + pulse * 0.35);
            Stamp(dc, star, ivory, new Rect(188 + 640 * fraction, 383, 24, 36));
            dc.Pop();
            Stamp(dc, wash, red, new Rect(399, 434, 242, 51));
            Label(dc, known ? (int)(100 * fraction) + "%" : "Working…", caps, ivory, 27, 458);
        }
        Label(dc, Progress.Failed ? "Close this window and try again." :
            Progress.LaunchingGame ? "The game will open automatically." :
            Progress.Finished ? "Close this window and launch Fellwater." :
            "Preparation will continue if you close this window.", book, ivory, 18, 535);
    }

}

static class CacheWindow
{
    [STAThread]
    static int Main(string[] args)
    {
        try
        {
            Directory.SetCurrentDirectory(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, @"..\.."));
            var view = new CacheView(args.Length >= 2 && args[1] == "--play");
            bool first;
            using (var guard = new Mutex(false, @"Local\FellwaterPrepareGameCache", out first))
            {
                if (!first) throw new InvalidOperationException("Fellwater is already starting or preparing the cache.");
                if (args.Length == 0 || !File.Exists(args[0]))
                    throw new FileNotFoundException("Update the UE 5.9 path in the launcher.");
                if (!File.Exists(@"Binaries\Win64\UnrealEditor-Fellwater.dll"))
                    throw new FileNotFoundException("Build FellwaterEditor Win64 Development first.");
                foreach (Process process in Process.GetProcesses())
                using (process)
                    if (Regex.IsMatch(process.ProcessName, @"^(UnrealEditor(-Cmd)?|Fellwater(-Win64-.*)?)$", RegexOptions.IgnoreCase))
                        throw new InvalidOperationException("Close Unreal Editor and Fellwater or wait for cache preparation to finish.");
                return Run(view, args);
            }
        }
        catch (Exception ex)
        {
            MessageBox.Show(ex.Message, "Fellwater", MessageBoxButton.OK, MessageBoxImage.Warning);
            return 1;
        }
    }

    static int Run(CacheView view, string[] args)
    {
        bool play = view.Progress.LaunchingGame;
        string report = play ? @"Saved\Logs\Fellwater.log" : @"Saved\Logs\PrepareGameCache.log";
        var window = new Window { Title = play ? "Fellwater" : "Fellwater  ·  Shader and asset preparation", Content = view,
            WindowStartupLocation = WindowStartupLocation.CenterScreen, ResizeMode = ResizeMode.CanMinimize,
            SizeToContent = SizeToContent.WidthAndHeight, Background = Brushes.Black };
        long oldSize = File.Exists(report) ? new FileInfo(report).Length : -1;
        DateTime oldWrite = File.GetLastWriteTimeUtc(report);
        // No redirected pipes: closing the window must not interrupt the commandlet.
        string options = play
            ? " -game -NoSplash -NoLiveCoding -log=Fellwater.log " + string.Join(" ", args, 2, args.Length - 2)
            : " -run=DerivedDataCache -fill -projectonly -TargetPlatform=WindowsEditor -FellCacheProgress" +
              " -CacheShaderFormat=PCD3D_SM6 -corelimit=15 -unattended -NoP4 -NoLiveCoding -stdout -log=PrepareGameCache.log";
        var start = new ProcessStartInfo(args[0], "\"" + Path.GetFullPath("Fellwater.uproject") + "\"" + options)
            { UseShellExecute = false, CreateNoWindow = !play };
        if (play) start.EnvironmentVariables["UE_SKIP_UBT_SDK_SETUP"] = "1";
        var elapsed = Stopwatch.StartNew();
        using (var worker = Process.Start(start))
        {
            int interval = play ? CacheView.FrameMilliseconds : 80;
            var timer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(interval) };
            StreamReader reader = null;
            string tail = "";
            int ticks = 0;
            timer.Tick += delegate
            {
                view.InvalidateVisual();
                if (++ticks % (400 / interval) != 0) return;
                bool ended = worker.HasExited;
                try
                {
                    // Unreal replaces the previous log during startup.
                    if (reader == null && File.Exists(report) &&
                        (new FileInfo(report).Length != oldSize || File.GetLastWriteTimeUtc(report) != oldWrite))
                        reader = new StreamReader(File.Open(report, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete));
                    if (reader != null)
                    {
                        string[] lines = (tail + reader.ReadToEnd()).Split('\n');
                        for (int i = 0; i < lines.Length - 1; ++i) view.Progress.Read(lines[i]);
                        tail = lines[lines.Length - 1];
                    }
                    if (play)
                    {
                        if (ended && worker.ExitCode != 0) throw new InvalidOperationException("Check Saved/Logs/Fellwater.log for details.");
                        if (ended || view.Progress.Finished || elapsed.Elapsed.TotalMinutes > 5) window.Close();
                        return;
                    }
                    if (!ended) return;
                    view.Progress.Verify(worker.ExitCode, File.ReadAllText(report));
                }
                catch (Exception ex)
                {
                    if (!ended && ex is IOException) return;
                    view.Progress.Failed = true;
                    view.Progress.Stage("Preparation incomplete", ex.Message);
                }
                window.Title = "Fellwater  ·  " + view.Progress.Title;
                timer.Stop();
            };
            timer.Start();
            window.ShowDialog();
            timer.Stop();
            if (reader != null) reader.Dispose();
            return view.Progress.Failed ? 1 : 0;
        }
    }
}
