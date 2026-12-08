<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Run the Simple workspace in Windows Forms

For maintainers working on the Windows frontend. WinForms integrates with the Windows desktop and hosts the same Simple Browser editor as KDE. Windows workbench behavior uses the existing workspace API and source guards.

Build a Windows executable with the .NET 10 SDK. Use the WinForms component of the pinned WebView2 package and remove its unused WPF reference before assembly resolution.

<ui:copy id="windows-project">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>WinExe</OutputType>
    <TargetFramework>net10.0-windows10.0.19041.0</TargetFramework>
    <UseWindowsForms>true</UseWindowsForms>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
  </PropertyGroup>
  <PropertyGroup Condition="'$(HickoryRustEditor)' == 'true'">
    <DefineConstants>$(DefineConstants);HICKORY_RUST_EDITOR</DefineConstants>
  </PropertyGroup>
  <PropertyGroup Condition="'$(HickoryWindowsTestCdp)' == 'true'">
    <DefineConstants>$(DefineConstants);HICKORY_WINDOWS_TEST_CDP</DefineConstants>
  </PropertyGroup>
  <ItemGroup>
    <PackageReference Include="Microsoft.Web.WebView2" Version="1.0.4370.26" />
  </ItemGroup>
  <ItemGroup Condition="'$(HickoryRustEditor)' == 'true'">
    <ProjectReference Include="../../crates/hick-editor/examples/windows/control/Hickory.Editor.WinForms.csproj"
                      AdditionalProperties="HickEditorWebView2=true" />
  </ItemGroup>
  <Target Name="UseWinFormsWebView" BeforeTargets="ResolveAssemblyReferences">
    <ItemGroup>
      <Reference Remove="@(Reference)" Condition="'%(Reference.Filename)' == 'Microsoft.Web.WebView2.Wpf'" />
    </ItemGroup>
  </Target>
</Project>
</ui:copy>

<ui:file path="apps/windows-simple/HickorySimple.csproj"><ui:paste select="#windows-project"/></ui:file>

The launcher accepts a workspace folder or a file. With a file, open its containing folder and encode the workspace-relative path for the editor. With no argument, offer a local folder or a server that serves Simple Browser. Local opens still use the bundled host and the engine still authorizes requested paths. The remote choice is explicit and opens under a temporary WebView profile.

The welcome dialog keeps the address prerequisite on the Connect button. A
disabled WinForms button cannot handle its own mouse movement, so the button
row anchors the explanatory tooltip to the same bounds.

The welcome button and the editor's directory command share the WinForms folder
picker. A canceled picker yields no launch target.

<ui:copy id="windows-workspace-target">
namespace HickorySimple;

internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        try
        {
            var launch = WorkspaceLaunch.Parse(args);
            if (launch is null) return;
            using var workspace = new WorkspaceApplication(launch);
            Application.Run(workspace);
        }
        catch (Exception error)
        {
            MessageBox.Show(error.Message, "Hickory Simple", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }
}

internal sealed record WorkspaceLaunch(string Root, string? File, ushort Port, Uri? Server = null)
{
    public static WorkspaceLaunch? Parse(string[] args)
    {
        string? root = null;
        string? file = null;
        ushort port = 38174;
        var hasPort = false;
        for (var index = 0; index < args.Length; index++)
        {
            switch (args[index])
            {
                case "--blank-window" when args.Length == 1:
                    port = 0;
                    break;
                case "--port" when !hasPort && index + 1 < args.Length &&
                    ushort.TryParse(args[index + 1], out port):
                    hasPort = true;
                    index++;
                    break;
                case "--file" when file is null && index + 1 < args.Length:
                    file = args[++index];
                    break;
                case var path when root is null && !path.StartsWith("--", StringComparison.Ordinal):
                    root = path;
                    break;
                default:
                    throw new ArgumentException("Use HickorySimple.exe [folder or file] [--file relative/path] [--port 0–65535].");
            }
        }

        if (root is null)
        {
            var choice = ShowWelcome(allowServer: file is null);
            if (choice.Server is not null) return new WorkspaceLaunch("", null, 0, choice.Server);
            root = choice.Folder;
            if (root is null) return null;
        }

        root = Path.GetFullPath(root);
        if (System.IO.File.Exists(root) && file is null)
        {
            file = Path.GetFileName(root);
            root = Path.GetDirectoryName(root)!;
        }
        if (!Directory.Exists(root))
            throw new ArgumentException("Choose an existing workspace folder.");
        if (file is not null)
        {
            if (Path.IsPathRooted(file))
                throw new ArgumentException("Pass a workspace-relative file after --file.");
            var target = Path.GetFullPath(file, root);
            file = Path.GetRelativePath(root, target);
            if (file == ".." || file.StartsWith(@"..\", StringComparison.Ordinal) ||
                Path.IsPathRooted(file) || !System.IO.File.Exists(target))
                throw new ArgumentException("Choose an existing file inside the workspace.");
            file = file.Replace('\\', '/');
        }
        return new WorkspaceLaunch(root, file, port);
    }

    private static (string? Folder, Uri? Server) ShowWelcome(bool allowServer)
    {
        var folder = new TaskDialogButton("Open Directory…");
        var server = new TaskDialogButton("Connect to a Workspace Server…");
        var page = new TaskDialogPage
        {
            Caption = "Hickory Docs",
            Heading = "Welcome to Hickory Docs",
            DefaultButton = folder,
        };
        page.Buttons.Add(folder);
        if (allowServer) page.Buttons.Add(server);
        page.Buttons.Add(TaskDialogButton.Cancel);

        while (true)
        {
            var choice = TaskDialog.ShowDialog(page);
            if (choice == folder)
            {
                var path = PickFolder();
                if (path is not null) return (path, null);
            }
            else if (choice == server)
            {
                var address = PromptForServer();
                if (address is not null) return (null, address);
            }
            else return (null, null);
        }
    }

    internal static string? PickFolder(IWin32Window? owner = null)
    {
        using var picker = new FolderBrowserDialog { Description = "Open Directory" };
        return picker.ShowDialog(owner) == DialogResult.OK ? picker.SelectedPath : null;
    }

    private static Uri? PromptForServer()
    {
        using var prompt = new Form
        {
            Text = "Connect to a Workspace Server",
            AutoSize = true,
            AutoSizeMode = AutoSizeMode.GrowAndShrink,
            StartPosition = FormStartPosition.CenterScreen,
            FormBorderStyle = FormBorderStyle.FixedDialog,
            MaximizeBox = false,
            MinimizeBox = false,
        };
        var content = new FlowLayoutPanel
        {
            FlowDirection = FlowDirection.TopDown,
            AutoSize = true,
            WrapContents = false,
            Padding = new Padding(12),
        };
        var label = new Label { Text = "Workspace server address", AutoSize = true };
        var address = new TextBox { Width = 320, AccessibleName = label.Text, PlaceholderText = "https://server:port" };
        var buttons = new FlowLayoutPanel { AutoSize = true };
        const string missingAddress = "Enter the workspace server address.";
        using var connectionTip = new ToolTip();
        var connect = new Button { Text = "Connect", AutoSize = true, Enabled = false, AccessibleDescription = missingAddress };
        var showingConnectionTip = false;
        void HideConnectionTip()
        {
            if (!showingConnectionTip) return;
            connectionTip.Hide(buttons);
            showingConnectionTip = false;
        }

        // Disabled child windows leave mouse movement with the containing panel.
        buttons.MouseMove += (_, eventArgs) =>
        {
            if (connect.Enabled || !connect.Bounds.Contains(eventArgs.Location))
            {
                HideConnectionTip();
                return;
            }
            if (showingConnectionTip) return;
            connectionTip.Show(missingAddress, buttons, connect.Left, connect.Bottom + 2);
            showingConnectionTip = true;
        };
        buttons.MouseLeave += (_, _) => HideConnectionTip();
        var cancel = new Button { Text = "Cancel", AutoSize = true, DialogResult = DialogResult.Cancel };
        Uri? result = null;
        address.TextChanged += (_, _) =>
        {
            connect.Enabled = !string.IsNullOrWhiteSpace(address.Text);
            connect.AccessibleDescription = connect.Enabled ? null : missingAddress;
            if (connect.Enabled) HideConnectionTip();
        };
        connect.Click += (_, _) =>
        {
            if (!Uri.TryCreate(address.Text.Trim(), UriKind.Absolute, out var url) ||
                url.Scheme is not ("http" or "https") || url.Host.Length == 0 ||
                url.UserInfo.Length != 0 || url.GetLeftPart(UriPartial.Authority).Contains('@') ||
                url.AbsolutePath != "/" || url.Query.Length != 0 || url.Fragment.Length != 0 || url.Port == 0)
            {
                MessageBox.Show(prompt, "Enter the server’s HTTP or HTTPS address, without a path or credentials.",
                    "Invalid workspace address", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                address.Focus();
                return;
            }
            result = new Uri(url, "/simple.html");
            prompt.DialogResult = DialogResult.OK;
        };
        buttons.Controls.AddRange([connect, cancel]);
        content.Controls.AddRange([label, address, buttons]);
        prompt.Controls.Add(content);
        prompt.AcceptButton = connect;
        prompt.CancelButton = cancel;
        return prompt.ShowDialog() == DialogResult.OK ? result : null;
    }

    public Uri EditorUri(int boundPort) => new UriBuilder("http", "127.0.0.1", boundPort, "/simple.html")
    {
        Query = File is null ? "" : $"path={Uri.EscapeDataString(File)}"
    }.Uri;
}
</ui:copy>

<ui:file path="apps/windows-simple/Program.cs"><ui:paste select="#windows-workspace-target"/></ui:file>

Start the same local host as KDE, with the browser assets beside it. A readiness response must identify the actual port before WebView2 navigates. Keep the process input open until the last window closes, then use EOF so the engine can detach its client.

<ui:copy id="windows-workspace-process">
using System.Diagnostics;

namespace HickorySimple;

internal sealed class WorkspaceHost : IDisposable
{
    private const string ReadyPrefix = "HICKORY_SIMPLE_PORT ";
    private readonly Process process;
    private readonly TaskCompletionSource<ushort> ready = new(TaskCreationOptions.RunContinuationsAsynchronously);
    private string? lastError;

    public WorkspaceHost(WorkspaceLaunch workspace)
    {
        var info = new ProcessStartInfo(Path.Combine(AppContext.BaseDirectory, "hickory-simple-host.exe"))
        {
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardInput = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
        };
        foreach (var argument in new[] {
            "--workspace-host", workspace.Root, Path.Combine(AppContext.BaseDirectory, "web"),
            workspace.Port.ToString(System.Globalization.CultureInfo.InvariantCulture)
        })
            info.ArgumentList.Add(argument);
        process = new Process { StartInfo = info };
        process.OutputDataReceived += (_, eventArgs) =>
        {
            var line = eventArgs.Data;
            if (line is null)
                ready.TrySetException(new IOException("The workspace host stopped before opening the editor."));
            else if (line.StartsWith(ReadyPrefix, StringComparison.Ordinal) &&
                ushort.TryParse(line.AsSpan(ReadyPrefix.Length), out var port) &&
                port > 0 && (workspace.Port == 0 || workspace.Port == port))
                ready.TrySetResult(port);
        };
        process.ErrorDataReceived += (_, eventArgs) =>
        {
            if (!string.IsNullOrWhiteSpace(eventArgs.Data)) lastError = eventArgs.Data;
        };
        try
        {
            if (!process.Start()) throw new IOException("Could not start the workspace host.");
        }
        catch
        {
            process.Dispose();
            throw;
        }
        process.BeginErrorReadLine();
        process.BeginOutputReadLine();
    }

    public async Task<ushort> ReadyAsync()
    {
        try
        {
            return await ready.Task.WaitAsync(TimeSpan.FromSeconds(60));
        }
        catch (Exception error) when (error is IOException or TimeoutException)
        {
            if (process.HasExited) process.WaitForExit();
            throw new IOException(lastError ?? error.Message, error);
        }
    }

    public void Dispose()
    {
        using (process)
        {
            try
            {
                process.StandardInput.Close();
            }
            catch (IOException) { }
            if (!process.WaitForExit(6000))
            {
                try { process.Kill(); }
                catch (InvalidOperationException) when (process.HasExited) { }
                process.WaitForExit(2000);
            }
        }
    }
}
</ui:copy>

<ui:file path="apps/windows-simple/WorkspaceHost.cs"><ui:paste select="#windows-workspace-process"/></ui:file>

The application owns the workspace process. File → New Window starts a separate process at the native workspace chooser. A fixed port and per-workspace profile allow editor sessions to be recovered when reopening the workspace. The port-zero development option gets a temporary profile.

The WinForms thread context and the caller's `using` scope can both dispose
the application context. Close the workspace process and remove the temporary
profile once. [WinForms thread cleanup](https://source.dot.net/System.Windows.Forms/System/Windows/Forms/Application.ThreadContext.cs.html)

The mounted replay build passes its loopback debugger port through WebView2
environment options for temporary local profiles. Elevated runners require
the application API for this setting. Normal builds omit that test entry
point. [WebView2 runtime behavior](https://github.com/MicrosoftEdge/WebView2Feedback/issues/5645)

<ui:copy id="windows-window-lifetime">
using System.Security.Cryptography;
using System.Text;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace HickorySimple;

internal sealed class WorkspaceApplication : ApplicationContext
{
    private readonly WorkspaceLaunch launch;
    private readonly HashSet<WorkspaceWindow> windows = [];
    private readonly string profile;
    private WorkspaceHost? host;
    private Task<CoreWebView2Environment>? environment;
    private bool disposed;

    public WorkspaceApplication(WorkspaceLaunch launch)
    {
        this.launch = launch;
        var rootKey = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(launch.Root)));
        profile = launch.Port == 0
            ? Path.Combine(Path.GetTempPath(), "HickorySimple", Guid.NewGuid().ToString("N"))
            : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "HickorySimple", "Workspaces", rootKey, launch.Port.ToString());

        var window = AddWindow();
        window.Shown += async (_, _) =>
        {
            try
            {
                var address = launch.Server;
                if (address is null)
                {
                    host = new WorkspaceHost(launch);
                    address = launch.EditorUri(await host.ReadyAsync());
                }
                if (window.IsDisposed) return;
                await window.MountAsync(address, GetEnvironment(), OpenWindowAsync);
                if (!window.IsDisposed) window.Editor.Source = address;
            }
            catch (Exception error)
            {
                if (!window.IsDisposed) window.Fail(error.Message);
            }
        };
        window.Show();
    }

    private Task<CoreWebView2Environment> GetEnvironment() => environment ??= CreateEnvironment();

    private Task<CoreWebView2Environment> CreateEnvironment()
    {
#if HICKORY_WINDOWS_TEST_CDP
        if (launch.Server is null && launch.Port == 0 &&
            ushort.TryParse(Environment.GetEnvironmentVariable("HICKORY_WINDOWS_TEST_CDP_PORT"),
                System.Globalization.NumberStyles.None, System.Globalization.CultureInfo.InvariantCulture, out var port) &&
            port > 0)
        {
            var arguments = FormattableString.Invariant($"--remote-debugging-port={port} --remote-debugging-address=127.0.0.1");
            return CoreWebView2Environment.CreateAsync(userDataFolder: profile,
                options: new CoreWebView2EnvironmentOptions(arguments));
        }
#endif
        return CoreWebView2Environment.CreateAsync(userDataFolder: profile);
    }

    private WorkspaceWindow AddWindow()
    {
        var window = new WorkspaceWindow(launch.Server is null);
        windows.Add(window);
        window.FormClosed += (_, _) =>
        {
            windows.Remove(window);
            if (windows.Count == 0) ExitThread();
        };
        return window;
    }

    private async Task OpenWindowAsync(Uri address, CoreWebView2NewWindowRequestedEventArgs request)
    {
        var window = AddWindow();
        try
        {
            window.Show();
            await window.MountAsync(address, GetEnvironment(), OpenWindowAsync);
            if (!window.IsDisposed) request.NewWindow = window.Editor.CoreWebView2;
        }
        catch (Exception error)
        {
            if (!window.IsDisposed) window.Fail(error.Message);
        }
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing && !disposed)
        {
            disposed = true;
            host?.Dispose();
            if (launch.Port == 0)
            {
                try { Directory.Delete(profile, recursive: true); }
                catch (IOException) { }
                catch (UnauthorizedAccessException) { }
            }
        }
        base.Dispose(disposing);
    }
}
</ui:copy>

<ui:file path="apps/windows-simple/WorkspaceApplication.cs"><ui:paste select="#windows-window-lifetime"/></ui:file>

The form fills its client area with the shared editor. Keep workspace navigation inside its loopback page, send explicitly opened external HTTP links to the default browser, and admit clipboard reads through a native prompt. Before closing, ask the editor to evaluate its usual unsaved-changes guard, then use a WinForms confirmation when required.
Set the native caption before WebView2 begins loading the workspace.

A user-initiated popup to the exact workspace action invokes the native picker.
Start the selected directory in a separate local host so the originating window
retains its documents. The renderer receives neither the chosen path nor a
general-purpose host interface.

<ui:copy id="windows-editor-surface">
using System.Diagnostics;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace HickorySimple;

internal sealed class WorkspaceWindow : Form
{
    private readonly Label status = new() { Dock = DockStyle.Fill, TextAlign = ContentAlignment.MiddleCenter,
        Text = "Opening workspace…" };
    public WebView2 Editor { get; } = new() { Dock = DockStyle.Fill, Visible = false };
    private bool editorLoaded;
    private bool closing;
    private bool closeApproved;
#if HICKORY_RUST_EDITOR
    private readonly bool localWorkspace;
    private NativeSourceBridge? sourceBridge;
#endif

    public WorkspaceWindow(bool localWorkspace)
    {
#if HICKORY_RUST_EDITOR
        this.localWorkspace = localWorkspace;
#endif
        Text = "Hickory Docs";
        ClientSize = new Size(1120, 760);
        Controls.Add(status);
        Controls.Add(Editor);
    }

    public async Task MountAsync(Uri workspace, Task<CoreWebView2Environment> environment,
        Func<Uri, CoreWebView2NewWindowRequestedEventArgs, Task> openWindow)
    {
        var selected = await environment;
        if (IsDisposed) return;
        await Editor.EnsureCoreWebView2Async(selected);
        if (IsDisposed) return;
        var core = Editor.CoreWebView2;
        core.Settings.AreHostObjectsAllowed = false;
        core.Settings.IsWebMessageEnabled = false;
        core.Settings.AreDevToolsEnabled = false;
        core.Settings.AreDefaultScriptDialogsEnabled = true;
        await core.AddScriptToExecuteOnDocumentCreatedAsync(
            "Object.defineProperty(window, 'hickoryDesktopFolderPicker', { value: true });");
        if (IsDisposed) return;
#if HICKORY_RUST_EDITOR
        if (localWorkspace)
        {
            sourceBridge = new NativeSourceBridge(this, Editor, uri => IsWorkspacePage(uri, workspace));
            await core.AddScriptToExecuteOnDocumentCreatedAsync(sourceBridge.PageScript);
            if (IsDisposed) return;
        }
#endif
        core.NavigationStarting += (_, request) =>
        {
            if (IsWorkspacePage(request.Uri, workspace)) return;
            request.Cancel = true;
            if (request.IsUserInitiated && !request.IsRedirected) OpenExternal(request.Uri, workspace);
        };
        core.NewWindowRequested += async (_, request) =>
        {
            request.Handled = true;
            if (!request.IsUserInitiated) return;
            if (!IsWorkspacePage(request.Uri, workspace))
            {
                OpenExternal(request.Uri, workspace);
                return;
            }

            var address = new Uri(request.Uri);
            if (address.Query == "?open-directory" && address.Fragment.Length == 0)
            {
                BeginInvoke(OpenLocalDirectory);
                return;
            }
            if (address.Query == "?blank-window")
            {
                try
                {
                    Process.Start(new ProcessStartInfo(Application.ExecutablePath, "--blank-window"));
                }
                catch (Exception error)
                {
                    MessageBox.Show(this, error.Message, "Could not open another window",
                        MessageBoxButtons.OK, MessageBoxIcon.Error);
                }
                return;
            }

            using var deferral = request.GetDeferral();
            await Task.Yield();
            await openWindow(address, request);
        };
        core.PermissionRequested += async (_, request) =>
        {
            request.SavesInProfile = false;
            request.State = CoreWebView2PermissionState.Deny;
            if (request.PermissionKind != CoreWebView2PermissionKind.ClipboardRead ||
                !request.IsUserInitiated || !SameOrigin(request.Uri, workspace)) return;

            using var deferral = request.GetDeferral();
            await Task.Yield();
            if (!IsDisposed && MessageBox.Show(this,
                "Allow this workspace to read the clipboard for this editor request?",
                "Clipboard access", MessageBoxButtons.YesNo, MessageBoxIcon.Question,
                MessageBoxDefaultButton.Button2) == DialogResult.Yes)
                request.State = CoreWebView2PermissionState.Allow;
        };
        core.WindowCloseRequested += (_, _) => BeginInvoke(Close);
        core.NavigationCompleted += (_, result) =>
        {
            if (result.IsSuccess && IsWorkspacePage(core.Source, workspace))
            {
                editorLoaded = true;
                status.Visible = false;
                Editor.Visible = true;
            }
            else if (!editorLoaded && result.WebErrorStatus != CoreWebView2WebErrorStatus.OperationCanceled)
                Fail("The workspace could not load. Reopen Hickory and check that the workspace host is running.");
        };
        core.ProcessFailed += (_, failure) =>
        {
            if (failure.ProcessFailedKind is CoreWebView2ProcessFailedKind.BrowserProcessExited or
                CoreWebView2ProcessFailedKind.RenderProcessExited)
                Fail("The editor renderer stopped. Reopen Hickory and use Editor sessions to recover a draft.");
        };
    }

    private void OpenLocalDirectory()
    {
        try
        {
            var folder = WorkspaceLaunch.PickFolder(this);
            if (folder is null) return;
            var start = new ProcessStartInfo(Application.ExecutablePath);
            start.ArgumentList.Add("--port");
            start.ArgumentList.Add("0");
            start.ArgumentList.Add(folder);
            Process.Start(start);
        }
        catch (Exception error)
        {
            MessageBox.Show(this, error.Message, "Could not open directory", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }

    private static bool SameOrigin(string candidate, Uri workspace) =>
        Uri.TryCreate(candidate, UriKind.Absolute, out var uri) &&
        uri.UserInfo.Length == 0 && uri.Scheme == workspace.Scheme &&
        uri.Host == workspace.Host && uri.Port == workspace.Port;

    private static bool IsWorkspacePage(string candidate, Uri workspace) =>
        SameOrigin(candidate, workspace) && new Uri(candidate).AbsolutePath == "/simple.html";

    private void OpenExternal(string candidate, Uri workspace)
    {
        if (SameOrigin(candidate, workspace) || !Uri.TryCreate(candidate, UriKind.Absolute, out var uri) ||
            uri.Scheme is not ("http" or "https") || uri.Host.Length == 0 || uri.UserInfo.Length != 0)
            return;
        try { Process.Start(new ProcessStartInfo(uri.AbsoluteUri) { UseShellExecute = true }); }
        catch (System.ComponentModel.Win32Exception error)
        {
            BeginInvoke(() => MessageBox.Show(this, error.Message, "Could not open link"));
        }
    }

    public void Fail(string message)
    {
#if HICKORY_RUST_EDITOR
        sourceBridge?.Clear();
#endif
        Editor.Visible = false;
        status.Text = message;
        status.Visible = true;
    }

#if HICKORY_RUST_EDITOR
    protected override bool ProcessCmdKey(ref Message message, Keys keys) =>
        sourceBridge?.SaveFocusedPane(keys) == true || base.ProcessCmdKey(ref message, keys);
#endif

    protected override void OnFormClosing(FormClosingEventArgs args)
    {
        base.OnFormClosing(args);
        if (args.Cancel || !editorLoaded || closeApproved) return;
        args.Cancel = true;
        if (!closing) _ = ConfirmCloseAsync();
    }

    private async Task ConfirmCloseAsync()
    {
        closing = true;
        var message = "The editor has pending changes. Close this window anyway?";
        var needsConfirmation = true;
        try
        {
            // Ask the same synchronous guard used when the browser window is closed.
            var state = await Editor.ExecuteScriptAsync(
                "window.dispatchEvent(new Event('beforeunload', { cancelable: true }))")
                .WaitAsync(TimeSpan.FromSeconds(3));
            needsConfirmation = state != "true";
        }
        catch (Exception error) when (error is TimeoutException or InvalidOperationException or
            System.Runtime.InteropServices.COMException)
        {
            message = "Hickory could not check for unsaved changes. Close this window anyway?";
        }

        closeApproved = !needsConfirmation || MessageBox.Show(this, message, "Close workspace",
            MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) == DialogResult.Yes;
        closing = false;
        if (closeApproved && !IsDisposed) BeginInvoke(Close);
    }
}
</ui:copy>

<ui:file path="apps/windows-simple/WorkspaceWindow.cs"><ui:paste select="#windows-editor-surface"/></ui:file>

## Connect the native source pane on Windows

Build with `HICKORY_RUST_EDITOR=1` to embed the WinForms source control in a
local workspace window. WebView2 still owns the file tree and workspace actions.
Restrict native pane messages to the top-level local workspace page. Position
each native pane over its browser placeholder in device pixels and release it
when its page navigates. Post only revision-tagged edits and Save requests back
to the workspace. The existing workspace source guard owns disk writes.
Encode and index a source document on a worker while the browser shows its
opening text. A closed or replaced page retires the pending open. Only the
current request can mount the resulting WinForms control on the UI thread.
Replace All and its history steps post the complete range list against one
revision so the browser can update the draft once.
Set `HICKORY_RUST_ROOM=1` to use the same guarded room admission and draft
confirmation as KDE. The native replica opens on saved text while admission
is pending. Plain files and documents above the room limit keep standalone editing.

The desktop source bridge checks the pane revision before forwarding paint ranges to RichEdit. Source, selection and scroll remain owned by the native editor.

The WinForms popup is drawn over the native source control. Keep its focus on
the caret for keyboard acceptance and Undo. The bridge reports edits before
language requests for that revision. Moving the caret or starting composition
retires pending offers. A completion arrives as one checked native replacement
batch and follows the ordinary workspace edit delivery path.
Inspect the committed native character message to match provider punctuation.
That gives the popup the character produced by the keyboard layout. A prepared
edit owns the message only while the same row, source and caret are current.

<ui:copy id="windows-native-source-bridge">
#if HICKORY_RUST_EDITOR
using System.Text;
using System.Text.Json;
using System.Net.WebSockets;
using System.Security.Cryptography;
using Hickory.Editor;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace HickorySimple;

internal sealed class NativeSourceBridge
{
    private const string Channel = "hickory-source";
    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);
    private static readonly UTF8Encoding Utf8 = new(false, true);
    private readonly Form owner;
    private readonly WebView2 view;
    private readonly CoreWebView2 core;
    private readonly Func<string, bool> isWorkspacePage;
    private readonly Dictionary<Guid, Pane> panes = [];
    private readonly Dictionary<Guid, Request> pendingOpens = [];
    private (Guid Page, bool Studio, bool Dark, int[]? Semantic) editorPalette;
    private readonly bool collaboration = Environment.GetEnvironmentVariable("HICKORY_RUST_ROOM") == "1";

    private sealed record HoverProbe(long Revision, HickoryEditor.WorkspaceHoverTarget Target)
    {
        public bool Painted { get; set; }
    }

    private sealed class Pane(Guid page, HickoryEditor editor)
    {
        public Guid Page { get; } = page;
        public HickoryEditor Editor { get; } = editor;
        public CancellationTokenSource? Room { get; set; }
        public TaskCompletionSource<bool>? PendingAdmission { get; set; }
        public int AdmissionTicket { get; set; }
        public int Revision { get; set; }
        public long DeliveredRevision { get; set; }
        public long? LanguageCaret { get; set; }
        public long LanguageAnchor { get; set; }
        public bool LanguageLinked { get; set; }
        public long LanguageRevision { get; set; } = -1;
        public long ViewRevision { get; set; } = -1;
        public (long Anchor, long Caret) CommandSelection { get; set; }
        public int SelectionEpoch { get; set; }
        public int SourceCommandTicket { get; set; }
        public int PendingSourceCommandTicket { get; set; }
        public int HoverTicket { get; set; }
        public HoverProbe? Hover { get; set; }
        public HickoryEditor.WorkspaceView? LastView { get; set; }
        public Rectangle Occlusion { get; set; }
        public int LanguageSequence { get; set; }
        public bool LanguageQueued { get; set; }
        public bool OfferRequested { get; set; }
        public bool ChoicePending { get; set; }
        public bool Navigating { get; set; }
        public (long Revision, string Text)? BatchContinuation { get; set; }
        public CaretLanguagePopup? Popup { get; set; }
    }

    private sealed record Request(string Channel, string Operation, Guid Page, Guid Id, int Ticket,
        string? Text, long Revision, long Caret, bool ReadOnly, bool Markdown,
        int X, int Y, int Width, int Height, double Scale, string? Document, int Admission, bool Allow,
        long[][]? Ranges, int Sequence, string? Query, long Anchor, int[]? Colors, HickoryEditor.InlayHint[]? Hints,
        HickoryEditor.Diagnostic[]? Diagnostics);

    public string PageScript => Script.Replace("__HICKORY_ROOM__", collaboration ? "true" : "false", StringComparison.Ordinal);

    public NativeSourceBridge(Form owner, WebView2 view, Func<string, bool> isWorkspacePage)
    {
        this.owner = owner;
        this.view = view;
        this.isWorkspacePage = isWorkspacePage;
        core = view.CoreWebView2;
        core.Settings.IsWebMessageEnabled = true;
        core.WebMessageReceived += Receive;
        core.ContentLoading += (_, _) => Clear();
    }

    private void Receive(object? sender, CoreWebView2WebMessageReceivedEventArgs args)
    {
        if (owner.IsDisposed || !isWorkspacePage(args.Source) || !isWorkspacePage(core.Source)) return;
        Request? message;
        try { message = JsonSerializer.Deserialize<Request>(args.WebMessageAsJson, Json); }
        catch (JsonException) { return; }
        if (message is not { Channel: Channel } || message.Page == Guid.Empty) return;
        if (message.Operation == "palette" && message.Text is ("classic" or "studio"))
        {
            editorPalette = (message.Page, message.Text == "studio", message.Allow, message.Colors);
            foreach (var current in panes.Values)
                if (current.Page == message.Page) ApplyEditorPalette(current.Editor, current.Page);
            return;
        }
        if (message.Operation == "applyReviewedDraftGroup")
        {
            Reply(message, ApplyReviewedDraftGroup(message));
            return;
        }
        if (message.Id == Guid.Empty) return;

        if (message.Operation is "open" or "openRoom")
        {
            _ = OpenAsync(message, args.Source);
            return;
        }
        if (!panes.TryGetValue(message.Id, out var pane) || pane.Page != message.Page)
        {
            if (message.Operation is "replace" or "applyCompletion") Reply(message, false);
            if (message.Operation == "minimapDensity") ReplyMinimapDensity(message, null);
            if (message.Operation == "applySelectionCommand") ReplySelectionCommand(message, -1);
            if (message.Operation == "close" && pendingOpens.TryGetValue(message.Id, out var pending) && pending.Page == message.Page)
            {
                pendingOpens.Remove(message.Id);
                Reply(pending, false);
            }
            return;
        }
        switch (message.Operation)
        {
            case "replace":
                var replaced = message.Text is { } source &&
                    pane.Editor.SynchronizeWorkspaceSource(message.Revision, source, message.Caret);
                if (replaced)
                {
                    ClearHover(message.Id, pane);
                    pane.DeliveredRevision = pane.Editor.WorkspaceRevision;
                    DismissCaret(message.Id, pane);
                    QueueCaret(message.Id, pane);
                }
                Reply(message, replaced);
                break;
            case "place":
                var previousBounds = pane.Editor.Bounds;
                Place(pane.Editor, message);
                if (pane.Editor.Bounds != previousBounds) ClearHover(message.Id, pane);
                UpdateOcclusion(pane);
                PlaceCaretPopup(pane);
                QueueCaret(message.Id, pane);
                break;
            case "occlude":
                pane.Occlusion = PixelBounds(message);
                UpdateOcclusion(pane);
                break;
            case "minimapDensity":
                ReplyMinimapDensity(message, CurrentMinimapRevision(pane, message.Revision)
                    ? pane.Editor.ReadMinimapDensity(message.Width) : null);
                break;
            case "scrollMinimap":
                if (pane.Editor.Visible && CurrentMinimapRevision(pane, message.Revision) &&
                    pane.Editor.ScrollWorkspaceMinimap(message.Caret, message.Allow)) QueueCaret(message.Id, pane);
                break;
            case "reveal":
                Reply(message, RevealWorkspaceSelection(message, pane));
                break;
            case "applyReviewedDraft":
                Reply(message, ApplyReviewedDraft(message, pane));
                break;
            case "sourcePairPath":
                if (message.Text is { } path) pane.Editor.SetWorkspaceSourcePairPath(path);
                break;
            case "readOnly":
                if (pane.Room is null) pane.Editor.ReadOnly = message.ReadOnly;
                break;
            case "authorship":
                var revision = pane.Room is null ? pane.Editor.WorkspaceRevision : pane.Revision;
                if (message.Revision == revision && message.Ranges is { } ranges)
                    pane.Editor.PresentAuthorship(ranges);
                break;
            case "semanticColors":
                if (pane.Room is null && message.Revision == pane.DeliveredRevision && message.Ranges is { } semantic)
                    pane.Editor.PresentSemanticColors(message.Revision, semantic);
                break;
            case "inlayHints":
                if (pane.Room is null && message.Revision == pane.DeliveredRevision && message.Hints is { } hints)
                    pane.Editor.PresentInlayHints(message.Revision, hints);
                break;
            case "diagnostics":
                if (pane.Room is null && message.Revision == pane.DeliveredRevision && message.Diagnostics is { } diagnostics)
                    pane.Editor.PresentDiagnostics(message.Revision, diagnostics);
                break;
            case "find":
                if (pane.Editor.Visible) pane.Editor.OpenFind();
                break;
            case "requestSourceCommand":
                if (message.Query is { } command) RequestSourceCommand(message.Id, pane, command);
                break;
            case "applySelectionCommand":
                ReplySelectionCommand(message, ApplySelectionCommand(message, pane));
                break;
            case "requestCompletion":
                if (pane.Room is null && pane.Editor.Visible && !pane.Editor.ReadOnly)
                {
                    pane.Editor.FocusWorkspaceSource();
                    ReportCaret(message.Id, pane, "explicit");
                }
                break;
            case "caretLanguage":
                PresentCaretLanguage(message, pane);
                break;
            case "sourceHover":
                if (pane.Hover is { } hover && hover.Revision == message.Revision && pane.HoverTicket == message.Sequence &&
                    pane.DeliveredRevision == hover.Revision && pane.Editor.WorkspaceRevision == hover.Revision &&
                    message.Text is { Length: <= 8192 } documentation)
                    hover.Painted |= pane.Editor.PresentWorkspaceHover(hover.Target, documentation);
                break;
            case "requestNavigation":
                if (pane.Room is null && pane.Editor.Visible && message.Query is { Length: <= 32 } query &&
                    message.Text is { Length: <= 4096 } text)
                {
                    pane.Editor.FocusWorkspaceSource();
                    ReportCaret(message.Id, pane, "navigation:" + query, text);
                }
                break;
            case "applyCompletion":
                Reply(message, ApplyCaretCompletion(message, pane));
                break;
            case "admitRoom":
                if (pane.AdmissionTicket == message.Admission) pane.PendingAdmission?.TrySetResult(message.Allow);
                break;
            case "close":
                panes.Remove(message.Id);
                Close(pane);
                break;
        }
    }

    private async Task OpenAsync(Request message, string origin)
    {
        var live = message.Operation == "openRoom";
        if (message.Text is not { } source || panes.ContainsKey(message.Id) || pendingOpens.ContainsKey(message.Id)
            || live && (!collaboration || message.Document is not { Length: > 0 and <= 256 }))
        {
            Reply(message, false);
            return;
        }
        pendingOpens.Add(message.Id, message);
        bool Current() => !owner.IsDisposed && !owner.Disposing && !view.IsDisposed &&
            pendingOpens.TryGetValue(message.Id, out var pending) && ReferenceEquals(pending, message) &&
            isWorkspacePage(origin) && isWorkspacePage(core.Source);

        try
        {
            using var prepared = await Task.Run(() =>
            {
                if (live && Utf8.GetByteCount(source) > 4 * 1024 * 1024) return null;
                return HickoryEditor.PrepareSource(Utf8.GetBytes(source),
                    live ? (uint)RandomNumberGenerator.GetInt32(1, int.MaxValue) : null);
            });
            if (!Current()) return;
            if (prepared is null) { Reply(message, false); return; }
            var editor = prepared.Mount();
            var mounted = false;
            try { mounted = Mount(message, live, editor); }
            finally
            {
                if (!mounted)
                {
                    if (panes.Remove(message.Id, out var pane)) Close(pane);
                    else editor.Dispose();
                }
            }
            Reply(message, mounted);
        }
        catch (Exception error) when (error is ArgumentException or InvalidOperationException or DllNotFoundException or EntryPointNotFoundException or NotSupportedException)
        {
            if (Current()) Reply(message, false);
        }
        finally
        {
            if (pendingOpens.TryGetValue(message.Id, out var pending) && ReferenceEquals(pending, message))
                pendingOpens.Remove(message.Id);
        }
    }

    private void ApplyEditorPalette(HickoryEditor editor, Guid page)
    {
        var studio = editorPalette.Page == page && editorPalette.Studio;
        var dark = editorPalette.Page == page && editorPalette.Dark;
        if (SystemInformation.HighContrast)
        {
            editor.SetSourceColors(SystemColors.Window, SystemColors.WindowText);
            return;
        }
        var background = studio ? (dark ? 0x202632 : 0xf6f8fa) : (dark ? 0x1e1e1e : 0xffffff);
        var foreground = studio ? (dark ? 0xe2e8f0 : 0x24292f) : (dark ? 0xd4d4d4 : 0x202020);
        editor.SetSourceColors(Color.FromArgb(background | unchecked((int)0xff000000)),
            Color.FromArgb(foreground | unchecked((int)0xff000000)), editorPalette.Page == page ? editorPalette.Semantic : null);
    }

    private bool Mount(Request message, bool live, HickoryEditor editor)
    {
        editor.Visible = false;
        editor.Font = new Font("Consolas", 10f);
        ApplyEditorPalette(editor, message.Page);
        if (!live) editor.ReadOnly = true;
        owner.Controls.Add(editor);
        if (!editor.RevealSourceOffset(message.Caret)) return false;
        var pane = new Pane(message.Page, editor);
        panes.Add(message.Id, pane);
        editor.Enter += (_, _) => Post(new { channel = Channel, kind = "sourceFocused", pane.Page, message.Id });
        editor.WorkspaceCaretChanged += () =>
        {
            if (editor.ReadWorkspaceView() is { } view) ObserveCommandSelection(pane, view);
            ClearHover(message.Id, pane);
            QueueCaret(message.Id, pane);
        };
        if (!live)
        {
            editor.WorkspaceCaretInvalidated += () =>
            {
                pane.PendingSourceCommandTicket = 0;
                ClearHover(message.Id, pane);
                DismissCaret(message.Id, pane);
            };
            editor.WorkspaceHoverRequested += () => RequestHover(message.Id, pane, pointer: true);
            editor.WorkspaceHoverPointerInvalidated += () =>
            {
                if (pane.Hover is { Target.Pointer: true } hover && editor.ReadWorkspaceHover(pointer: true) != hover.Target)
                    ClearHover(message.Id, pane);
            };
            editor.SetWorkspaceCaretKeyHandler(keys => HandleCaretKey(message.Id, pane, keys));
            editor.SetWorkspaceCaretTextHandler(text => CommitCaretCharacter(message.Id, pane, text));
            editor.WorkspaceEditDelivered += (edit, keyboard) =>
            {
                if (edit.Batch is { } edits)
                    Post(new { channel = Channel, kind = "batchEdit", message.Page, message.Id, edit.BaseRevision, edits, edit.Caret });
                else
                    Post(new { channel = Channel, kind = "edit", message.Page, message.Id,
                        edit.BaseRevision, edit.Start, edit.End, edit.Text });
                ClearHover(message.Id, pane);
                pane.DeliveredRevision = edit.BaseRevision + 1;
                var continuation = pane.BatchContinuation;
                pane.BatchContinuation = null;
                if (editor.WorkspaceRevision == pane.DeliveredRevision)
                {
                    if (edit.Batch is not null && continuation is { } committed && committed.Revision == edit.BaseRevision)
                        ReportCaret(message.Id, pane, "typed", committed.Text);
                    else
                        ReportCaret(message.Id, pane, keyboard ? "typed" : "caret", edit.Text);
                }
            };
        }
        var wrapping = Environment.GetEnvironmentVariable("HICKORY_RUST_WRAP");
        if (wrapping == "code") editor.SetSoftWrap(SoftWrap.Code);
        if (wrapping == "prose") editor.SetSoftWrap(SoftWrap.Prose);
        if (message.Markdown) editor.ConfigureMarkdownPreviews(true, KatexEquationPreview.CreateFactory(),
            KatexEquationPreview.CreateFactory(inline: true));
        if (live)
        {
            _ = editor.Handle;
            pane.Room = new CancellationTokenSource();
            editor.ReplicaSourceEdited += edits =>
            {
                Post(new { channel = Channel, kind = "roomEdit", message.Page, message.Id, revision = pane.Revision++, edits });
                QueueCaret(message.Id, pane);
            };
            _ = RunRoom(message, pane);
        }
        return true;
    }

    private sealed record CaretRow(string Label, string Detail, string Info);
    private sealed record CaretHint(string Label, int[]? Active);
    private sealed record CaretReading(CaretRow[]? Rows, CaretHint? Hint, CaretCommits? Commits = null,
        HickoryEditor.Occurrence[]? Occurrences = null, bool Navigation = false, long[][]? Delimiters = null);
    private sealed record CompletionEdit(long From, long To, string Text);
    private sealed record CompletionBatch(CompletionEdit[]? Edits, long Caret, string? Typed, WorkspaceLinkedField[]? Fields = null);
    private sealed record CaretCommits(int Index, Dictionary<string, CompletionBatch>? Plans);

    private sealed class CaretLanguagePopup : Panel
    {
        private readonly PassiveList offers;
        private readonly PassiveText signature = new()
        {
            AccessibleName = "Call signature", ReadOnly = true, ScrollBars = RichTextBoxScrollBars.None,
            TabStop = false, BorderStyle = BorderStyle.None,
        };
        private readonly Label documentation = new() { AutoEllipsis = true };
        private CaretRow[] rows = [];
        private CaretCommits? commits;

        public CaretLanguagePopup(HickoryEditor editor, Action<int> choose)
        {
            Visible = false;
            AccessibleRole = AccessibleRole.Grouping;
            BorderStyle = BorderStyle.FixedSingle;
            SetStyle(ControlStyles.Selectable, false);
            BackColor = SystemColors.Window;
            ForeColor = SystemColors.WindowText;
            offers = new PassiveList(choose) { AccessibleName = "Completions", IntegralHeight = false, TabStop = false };
            Controls.AddRange([signature, offers, documentation]);
            editor.Controls.Add(this);
            offers.SelectedIndexChanged += (_, _) => UpdateDocumentation();
        }

        public void Present(CaretReading reading)
        {
            offers.AccessibleName = reading.Navigation ? "Source locations" : "Completions";
            signature.AccessibleName = reading.Navigation ? "Location query status" : "Call signature";
            commits = reading.Commits;
            var next = reading.Rows ?? [];
            if (!rows.SequenceEqual(next))
            {
                var previous = offers.SelectedIndex;
                rows = next;
                offers.BeginUpdate();
                try
                {
                    offers.Items.Clear();
                    foreach (var row in rows)
                        offers.Items.Add(string.IsNullOrEmpty(row.Detail) ? row.Label : row.Label + "  " + row.Detail);
                    if (rows.Length > 0) offers.SelectedIndex = Math.Clamp(previous, 0, rows.Length - 1);
                }
                finally { offers.EndUpdate(); }
            }
            offers.Visible = rows.Length > 0;
            UpdateDocumentation();

            signature.Clear();
            signature.Text = reading.Hint?.Label ?? "";
            string? activeParameter = null;
            signature.SelectAll();
            signature.SelectionFont = signature.Font;
            signature.Select(0, 0);
            if (reading.Hint?.Active is [var start, var end] && start >= 0 && end > start && end <= signature.TextLength)
            {
                signature.Select(start, end - start);
                using var emphasis = new Font(signature.Font, FontStyle.Bold);
                signature.SelectionFont = emphasis;
                signature.Select(0, 0);
                activeParameter = signature.Text.Substring(start, end - start);
            }
            // RichEdit's auxiliary HelpText is not consistent across UI
            // Automation providers. Name the native popup group after its
            // signature and active argument without shifting focus.
            var popupName = reading.Navigation ? "Source locations" : "Completions";
            if (!reading.Navigation && signature.TextLength > 0)
                popupName = "Call signature. " + signature.Text +
                  (activeParameter is null ? "" : ". Active parameter " + activeParameter);
            if (AccessibleName != popupName)
            {
                AccessibleName = popupName;
                AccessibilityNotifyClients(AccessibleEvents.NameChange, -1);
            }
            signature.BackColor = BackColor;
        }

        private void UpdateDocumentation()
        {
            var index = offers.SelectedIndex;
            documentation.Text = Contains(index) ? rows[index].Info : "";
        }

        public int Index => offers.SelectedIndex;
        public bool Contains(int index) => index >= 0 && index < rows.Length;
        public void MoveSelection(int step) => offers.SelectedIndex = (Index + step + rows.Length) % rows.Length;

        public CompletionBatch? CommitPlan(char character) => Contains(Index) && commits?.Index == Index
            ? commits.Plans?.GetValueOrDefault(character.ToString()) : null;

        public void Place(Rectangle caret)
        {
            var area = Parent!.ClientSize;
            if (area.Width < 40 || area.Height < 40 || rows.Length == 0 && signature.TextLength == 0) { Hide(); return; }
            var inset = 5 * DeviceDpi / 96;
            var width = Math.Min(360 * DeviceDpi / 96, area.Width);
            var bodyWidth = width - 2 * inset;
            var top = inset;
            if (signature.TextLength > 0)
            {
                var measured = TextRenderer.MeasureText(signature.Text, signature.Font, new Size(bodyWidth, 0), TextFormatFlags.WordBreak);
                var height = Math.Min(measured.Height + 5, Font.Height * 3);
                signature.SetBounds(inset, top, bodyWidth, height);
                top += height + inset;
            }
            signature.Visible = signature.TextLength > 0;
            if (rows.Length > 0)
            {
                var height = Math.Min(6, rows.Length) * offers.ItemHeight + 3;
                offers.SetBounds(inset, top, bodyWidth, height);
                top += height + inset;
            }
            offers.Visible = rows.Length > 0;
            documentation.Visible = !string.IsNullOrWhiteSpace(documentation.Text);
            if (documentation.Visible)
            {
                var measured = TextRenderer.MeasureText(documentation.Text, documentation.Font, new Size(bodyWidth, 0), TextFormatFlags.WordBreak);
                var height = Math.Min(measured.Height + 4, Font.Height * 4);
                documentation.SetBounds(inset, top, bodyWidth, height);
                top += height + inset;
            }
            var bounded = Math.Min(top + 2, area.Height);
            var below = caret.Bottom + 1;
            var preferred = below + bounded <= area.Height ? below : caret.Top - bounded;
            SetBounds(Math.Clamp(caret.Left, 0, area.Width - width), Math.Clamp(preferred, 0, area.Height - bounded), width, bounded);
            BringToFront();
            Show();
        }

        private sealed class PassiveList : ListBox
        {
            private readonly Action<int> choose;

            public PassiveList(Action<int> choose)
            {
                this.choose = choose;
                SetStyle(ControlStyles.Selectable, false);
            }
            protected override void WndProc(ref Message message)
            {
                if (message.Msg == 0x0201) // WM_LBUTTONDOWN
                {
                    var packed = (int)message.LParam;
                    var index = IndexFromPoint(new Point((short)packed, (short)(packed >> 16)));
                    if (index >= 0) choose(index);
                    return;
                }
                base.WndProc(ref message);
            }
        }

        private sealed class PassiveText : RichTextBox
        {
            public PassiveText() => SetStyle(ControlStyles.Selectable, false);
            protected override void WndProc(ref Message message)
            {
                if (message.Msg != 0x0201) base.WndProc(ref message);
            }
        }
    }

    private bool CurrentCaret(Pane pane, long revision, int sequence, bool includeLinked = false) =>
        pane.Room is null && pane.DeliveredRevision == revision && pane.Editor.WorkspaceRevision == revision &&
        pane.LanguageRevision == revision && pane.LanguageSequence == sequence && pane.LanguageCaret is long caret &&
        pane.Editor.ReadWorkspaceCaret(includeLinked) is { } native && native.Offset == caret &&
        native.Linked == pane.LanguageLinked && native.Anchor == pane.LanguageAnchor;

    private bool RevealWorkspaceSelection(Request request, Pane pane)
    {
        if (pane.Room is not null || !pane.Editor.Visible || request.Revision != pane.DeliveredRevision ||
            request.Text is not { Length: <= 1024 } saved) return false;
        HickoryEditor.WorkspaceView? reading = null;
        if (saved.Length != 0)
        {
            try { reading = JsonSerializer.Deserialize<HickoryEditor.WorkspaceView>(saved, Json); }
            catch (JsonException) { return false; }
        }
        if (!pane.Editor.RevealWorkspaceSelection(request.Revision, request.Anchor, request.Caret, reading)) return false;
        if (pane.Editor.ReadWorkspaceView() is { } after) ObserveCommandSelection(pane, after);
        DismissCaret(request.Id, pane);
        pane.Editor.FocusWorkspaceSource();
        QueueCaret(request.Id, pane);
        return true;
    }

    private static void PlaceCaretPopup(Pane pane)
    {
        if (pane.Popup is null) return;
        if (pane.Editor.ReadWorkspaceCaret(includeLinked: true) is { } native && native.Offset == pane.LanguageCaret &&
            pane.LanguageRevision == pane.Editor.WorkspaceRevision && native.Linked == pane.LanguageLinked &&
            native.Anchor == pane.LanguageAnchor)
            pane.Popup.Place(native.Bounds);
        else
            pane.Popup.Hide();
    }

    private void DismissCaret(Guid id, Pane pane)
    {
        pane.Editor.ClearWorkspaceCaretMarks();
        pane.Popup?.Hide();
        if (pane.LanguageCaret is null) return;
        pane.LanguageCaret = null;
        pane.LanguageLinked = false;
        pane.ChoicePending = pane.OfferRequested = false;
        pane.Navigating = false;
        Post(new { channel = Channel, kind = "caretLanguage", pane.Page, id,
            revision = pane.Editor.WorkspaceRevision, sequence = ++pane.LanguageSequence, caret = -1, reason = "dismiss", typed = "" });
    }

    private void QueueCaret(Guid id, Pane pane)
    {
        if (pane.LanguageQueued || !pane.Editor.IsHandleCreated || pane.Editor.IsDisposed) return;
        pane.LanguageQueued = true;
        pane.Editor.BeginInvoke(() =>
        {
            pane.LanguageQueued = false;
            if (!panes.TryGetValue(id, out var current) || current != pane) return;
            if (pane.Room is null) ReportCaret(id, pane);
            else ReportSourceView(id, pane, pane.Revision);
        });
    }

    private static bool CurrentMinimapRevision(Pane pane, long revision) =>
        pane.Room is null ? pane.DeliveredRevision == revision && pane.Editor.WorkspaceRevision == revision : pane.Revision == revision;

    private void ReportSourceView(Guid id, Pane pane, long revision)
    {
        if (pane.Editor.ReadWorkspaceView() is not { } reading || (pane.ViewRevision == revision && pane.LastView == reading)) return;
        pane.ViewRevision = revision;
        pane.LastView = reading;
        Post(new { channel = Channel, kind = "sourceView", pane.Page, id, revision, view = reading });
    }

    private void ReportCaret(Guid id, Pane pane, string reason = "caret", string typed = "")
    {
        if (pane.Editor.WorkspaceRevision != pane.DeliveredRevision) return;
        var revision = pane.Editor.WorkspaceRevision;
        ReportSourceView(id, pane, revision);
        if (pane.Editor.ReadWorkspaceCaret(includeLinked: true) is not { } native) { DismissCaret(id, pane); return; }
        if (reason == "caret" && pane.LanguageCaret == native.Offset && pane.LanguageRevision == revision &&
            pane.LanguageLinked == native.Linked && pane.LanguageAnchor == native.Anchor)
        {
            PlaceCaretPopup(pane);
            return;
        }
        pane.Editor.ClearWorkspaceCaretMarks();
        if (pane.Popup is { } popup)
        {
            popup.Present(new(null, null));
            popup.Hide();
        }
        pane.LanguageCaret = native.Offset;
        pane.LanguageAnchor = native.Anchor;
        pane.LanguageLinked = native.Linked;
        pane.LanguageRevision = revision;
        pane.ChoicePending = false;
        var explicitLinked = native.Linked && reason == "explicit";
        pane.OfferRequested = explicitLinked || (!native.Linked && reason != "caret");
        pane.Navigating = !native.Linked && reason.StartsWith("navigation:", StringComparison.Ordinal);
        Post(new { channel = Channel, kind = "caretLanguage", pane.Page, id,
            revision, sequence = ++pane.LanguageSequence, caret = native.Offset,
            reason = explicitLinked ? "linkedExplicit" : native.Linked ? "linked" : reason,
            typed = explicitLinked ? pane.Editor.ReadWorkspaceLinkedCompletion() : native.Linked ? "" : typed });
    }

    private void PresentCaretLanguage(Request request, Pane pane)
    {
        if (request.Text is not { Length: <= 1_048_576 } content ||
            !CurrentCaret(pane, request.Revision, request.Sequence, includeLinked: true)) return;
        CaretReading? reading;
        try { reading = JsonSerializer.Deserialize<CaretReading>(content, Json); }
        catch (JsonException) { return; }
        if (reading is null || reading.Rows is { Length: > 160 } || reading.Rows?.Any(row => row?.Label is null) == true) return;
        if (pane.LanguageLinked && (reading.Rows is null || (!pane.OfferRequested && reading.Rows.Length != 0) ||
                reading.Commits is not null || reading.Navigation)) return;
        if (reading.Occurrences is { } marks)
        {
            if (!pane.Editor.SetWorkspaceOccurrences(request.Revision, pane.LanguageCaret!.Value, marks)) return;
        }
        if (reading.Delimiters is { } delimiters)
        {
            if (delimiters.Length > 2 || delimiters.Any(row => row is not { Length: 3 } || row[2] is < 1 or > 2) ||
                !pane.Editor.SetWorkspaceDelimiters(request.Revision, pane.LanguageCaret!.Value,
                    delimiters.Select(row => new HickoryEditor.Occurrence(row[0], row[1], (int)row[2])).ToArray())) return;
        }
        if (reading.Rows is null) return;
        pane.Popup ??= new CaretLanguagePopup(pane.Editor, index => ChooseCaretRow(request.Id, pane, index, insert: true));
        pane.Popup.Present(reading);
        PlaceCaretPopup(pane);
    }

    private void ChooseCaretRow(Guid id, Pane pane, int index, bool insert)
    {
        var revision = pane.Editor.WorkspaceRevision;
        var sequence = pane.LanguageSequence;
        if (pane.Popup is not { } popup || !popup.Contains(index) || pane.ChoicePending ||
            (!pane.Navigating && pane.Editor.ReadOnly) ||
            !CurrentCaret(pane, revision, sequence, pane.OfferRequested)) return;
        pane.ChoicePending = true;
        popup.Present(new(null, null));
        popup.Hide();
        Post(new { channel = Channel, kind = "completionChosen", pane.Page, id, revision, sequence, index, insert });
    }

    private bool ApplyCaretCompletion(Request request, Pane pane)
    {
        if (!pane.ChoicePending || pane.Navigating || request.Text is not { Length: <= 8_388_608 } content ||
            !CurrentCaret(pane, request.Revision, request.Sequence, pane.OfferRequested)) return false;
        pane.ChoicePending = false;
        CompletionEdit[]? edits;
        WorkspaceLinkedField[]? fields = null;
        WorkspaceLinkedCompletion? linked = null;
        try
        {
            using var payload = JsonDocument.Parse(content);
            var root = payload.RootElement;
            if (root.ValueKind == JsonValueKind.Array)
                edits = root.Deserialize<CompletionEdit[]>(Json);
            else if (root.ValueKind == JsonValueKind.Object && root.TryGetProperty("edits", out var rows) &&
                root.TryGetProperty("fields", out var ranges))
            {
                edits = rows.Deserialize<CompletionEdit[]>(Json);
                fields = ranges.Deserialize<WorkspaceLinkedField[]>(Json);
                if (fields is not { Length: > 0 and <= 4096 }) return false;
                if (root.TryGetProperty("linked", out var state)) linked = state.Deserialize<WorkspaceLinkedCompletion>(Json);
            }
            else return false;
        }
        catch (JsonException) { return false; }
        if (pane.LanguageLinked != (linked is not null)) return false;
        return ApplyCaretEdits(request.Id, pane, request.Revision, edits, request.Caret, fields: fields, linked: linked);
    }

    private bool ApplyReviewedDraft(Request request, Pane pane)
    {
        if (pane.Room is not null || request.Revision != pane.DeliveredRevision ||
            !pane.Editor.Visible || request.Text is not { } text) return false;
        CompletionEdit[]? edits;
        (long Anchor, long Caret)? target = null;
        try
        {
            using var payload = JsonDocument.Parse(text);
            if (payload.RootElement.ValueKind != JsonValueKind.Object ||
                !payload.RootElement.TryGetProperty("edits", out var rows)) return false;
            if (payload.RootElement.TryGetProperty("commandTicket", out var commandTicket))
            {
                if (commandTicket.ValueKind != JsonValueKind.Number || !commandTicket.TryGetInt32(out var ticket) ||
                    ticket <= 0 || pane.PendingSourceCommandTicket != ticket) return false;
                pane.PendingSourceCommandTicket = 0;
            }
            edits = rows.Deserialize<CompletionEdit[]>(Json);
            var hasAnchor = payload.RootElement.TryGetProperty("anchor", out var anchor);
            var hasCaret = payload.RootElement.TryGetProperty("caret", out var caret);
            if (hasAnchor || hasCaret)
            {
                if (!hasAnchor || !hasCaret || anchor.ValueKind != JsonValueKind.Number || caret.ValueKind != JsonValueKind.Number ||
                    !anchor.TryGetInt64(out var start) || !caret.TryGetInt64(out var end)) return false;
                target = (start, end);
            }
        }
        catch (JsonException) { return false; }
        if (edits is not { Length: > 0 and <= 10_000 } || edits.Any(edit => edit?.Text is null) ||
            !pane.Editor.ApplyReviewedWorkspaceSource(request.Revision, request.Anchor, request.Caret,
                edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray(), target)) return false;
        DismissCaret(request.Id, pane);
        QueueCaret(request.Id, pane);
        return true;
    }

    private sealed record ReviewedDraft(Guid Id, long Revision, long Anchor, long Caret, CompletionEdit[]? Edits);

    private bool ApplyReviewedDraftGroup(Request request)
    {
        if (request.Text is not { } content) return false;
        ReviewedDraft[]? targets;
        try { targets = JsonSerializer.Deserialize<ReviewedDraft[]>(content, Json); }
        catch (JsonException) { return false; }
        if (targets is not { Length: > 0 and <= 64 }) return false;
        var prepared = new List<(ReviewedDraft Target, Pane Pane, HickoryEditor.PreparedWorkspaceDraft Draft)>();
        var seen = new HashSet<Guid>();
        try
        {
            foreach (var target in targets)
            {
                if (target?.Edits is not { Length: > 0 and <= 10_000 } edits || edits.Any(edit => edit?.Text is null) ||
                    !seen.Add(target.Id) || !panes.TryGetValue(target.Id, out var pane) || pane.Page != request.Page ||
                    pane.Room is not null || !pane.Editor.Visible || pane.DeliveredRevision != target.Revision) return false;
                var draft = pane.Editor.PrepareReviewedDraft(target.Revision, target.Anchor, target.Caret,
                    edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray());
                if (draft is null) return false;
                prepared.Add((target, pane, draft));
            }

            foreach (var entry in prepared) entry.Draft.Publish();
            foreach (var (target, pane, _) in prepared)
            {
                pane.DeliveredRevision = pane.Editor.WorkspaceRevision;
                DismissCaret(target.Id, pane);
                QueueCaret(target.Id, pane);
            }
            return true;
        }
        finally
        {
            foreach (var entry in prepared) entry.Draft.Dispose();
        }
    }

    private bool ApplyCaretEdits(Guid id, Pane pane, long revision, CompletionEdit[]? edits, long caret, string typed = "",
        WorkspaceLinkedField[]? fields = null, WorkspaceLinkedCompletion? linked = null)
    {
        if (edits is null || edits.Length > 10_000 || edits.Any(edit => edit?.Text is null) || fields is { Length: 0 or > 4096 }) return false;
        var replacements = edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray();
        var accepted = linked is not null && fields is not null
            ? pane.Editor.ContinueWorkspaceCompletion(revision, pane.LanguageAnchor, pane.LanguageCaret!.Value, replacements, caret, fields, linked)
            : pane.Editor.CompleteWorkspaceSource(revision, pane.LanguageCaret!.Value, replacements, caret, fields);
        if (!accepted) return false;
        var changed = pane.Editor.WorkspaceRevision != revision;
        if (typed.Length != 0 && changed) pane.BatchContinuation = (revision, typed);
        DismissCaret(id, pane);
        if (typed.Length != 0 && !changed) ReportCaret(id, pane, "typed", typed);
        else QueueCaret(id, pane);
        return true;
    }

    private bool CommitCaretCharacter(Guid id, Pane pane, char character)
    {
        if (pane.ChoicePending || pane.Navigating || pane.Popup is not { Visible: true } popup || popup.CommitPlan(character) is not { } plan)
            return false;
        var revision = pane.Editor.WorkspaceRevision;
        var typed = character.ToString();
        return CurrentCaret(pane, revision, pane.LanguageSequence) &&
            ApplyCaretEdits(id, pane, revision, plan.Edits, plan.Caret, plan.Typed == typed ? typed : "", plan.Fields);
    }

    private void ClearHover(Guid id, Pane pane)
    {
        if (pane.Hover is not { } hover) return;
        if (hover.Painted) pane.Editor.HideWorkspaceHover();
        pane.Hover = null;
        Post(new { channel = Channel, kind = "hoverChanged", pane.Page, id,
            revision = pane.DeliveredRevision, ticket = ++pane.HoverTicket, offset = -1 });
    }

    private bool RequestHover(Guid id, Pane pane, bool pointer)
    {
        if (pane.Room is not null || pane.Editor.WorkspaceRevision != pane.DeliveredRevision ||
            pane.Editor.ReadWorkspaceHover(pointer) is not { } target) return false;
        if (pointer && pane.Hover is { } previous && previous.Revision == pane.DeliveredRevision && previous.Target == target)
            return true;
        ClearHover(id, pane);
        var request = new HoverProbe(pane.DeliveredRevision, target);
        pane.Hover = request;
        if (!pointer) request.Painted = pane.Editor.PresentWorkspaceHover(target, "");
        Post(new { channel = Channel, kind = "hoverChanged", pane.Page, id,
            revision = request.Revision, ticket = ++pane.HoverTicket, offset = target.Offset });
        return true;
    }

    private static void ObserveCommandSelection(Pane pane, HickoryEditor.WorkspaceView view)
    {
        if (pane.CommandSelection == (view.Anchor, view.Caret)) return;
        pane.CommandSelection = (view.Anchor, view.Caret);
        pane.PendingSourceCommandTicket = 0;
        pane.SelectionEpoch++;
    }

    private int ApplySelectionCommand(Request request, Pane pane)
    {
        if (pane.Room is not null || !pane.Editor.Visible || request.Revision != pane.DeliveredRevision ||
            request.Sequence <= 0 || pane.PendingSourceCommandTicket != request.Sequence) return -1;
        pane.PendingSourceCommandTicket = 0;
        if (pane.Editor.ReadWorkspaceView() is not { } before || pane.CommandSelection != (before.Anchor, before.Caret) ||
            !pane.Editor.RevealWorkspaceSelection(request.Revision, request.Anchor, request.Caret, null)) return -1;
        if (pane.Editor.ReadWorkspaceView() is { } after) ObserveCommandSelection(pane, after);
        DismissCaret(request.Id, pane);
        QueueCaret(request.Id, pane);
        return pane.SelectionEpoch;
    }

    private bool RequestSourceCommand(Guid id, Pane pane, string command)
    {
        var selection = command is "expandSelection" or "shrinkSelection";
        if (pane.Room is not null || (!selection && pane.Editor.ReadOnly) || !pane.Editor.Visible ||
            pane.Editor.WorkspaceRevision != pane.DeliveredRevision || pane.Editor.ReadWorkspaceView() is not { } view) return false;
        pane.Editor.FocusWorkspaceSource();
        // RichEdit owns the current selection. Column commands need no provider response.
        if (command is "rectangle" or "cursorAbove" or "cursorBelow")
        {
            var accepted = command == "rectangle" ? pane.Editor.SelectSourceRectangle() :
                pane.Editor.AddSourceCursor(command == "cursorAbove" ? -1 : 1);
            if (accepted)
            {
                pane.PendingSourceCommandTicket = 0;
                DismissCaret(id, pane);
                Post(new { channel = Channel, kind = "sourceFocused", pane.Page, id });
            }
            return accepted;
        }
        ObserveCommandSelection(pane, view);
        var guarded = selection || command == "toggleLineComment";
        pane.PendingSourceCommandTicket = guarded ? ++pane.SourceCommandTicket : 0;
        Post(new { channel = Channel, kind = "sourceFocused", pane.Page, id });
        Post(new { channel = Channel, kind = "sourceCommand", pane.Page, id, command,
            revision = pane.DeliveredRevision, view.Anchor, view.Caret, epoch = pane.SelectionEpoch, sequence = pane.PendingSourceCommandTicket });
        return true;
    }

    private bool HandleCaretKey(Guid id, Pane pane, Keys keys)
    {
        if (keys == (Keys.Shift | Keys.F1)) return RequestHover(id, pane, pointer: false);
        ClearHover(id, pane);
        if (keys == Keys.Escape) pane.PendingSourceCommandTicket = 0;
        var sourceCommand = keys switch
        {
            Keys.Control | Keys.I => "expandSelection",
            Keys.Control | Keys.OemQuestion => "toggleLineComment",
            Keys.Alt | Keys.Up => "moveLinesUp",
            Keys.Alt | Keys.Down => "moveLinesDown",
            Keys.Alt | Keys.Shift | Keys.Down => "duplicateLines",
            Keys.Control | Keys.Shift | Keys.K => "deleteLines",
            _ => null,
        };
        if (sourceCommand is not null) return RequestSourceCommand(id, pane, sourceCommand);
        if (keys == (Keys.Control | Keys.OemPeriod))
        {
            if (pane.Editor.ReadOnly || pane.Editor.ReadWorkspaceCaret() is null) return false;
            ReportCaret(id, pane, "quickFix");
            return true;
        }
        if (keys == (Keys.Control | Keys.Alt | Keys.Left) || keys == (Keys.Control | Keys.Alt | Keys.Right))
        {
            if (pane.Editor.ReadWorkspaceView() is null) return false;
            Post(new { channel = Channel, kind = "historyRequested", pane.Page, id,
                direction = (keys & Keys.KeyCode) == Keys.Left ? -1 : 1 });
            return true;
        }
        if (keys == Keys.F12 || keys == (Keys.Shift | Keys.F12) || keys == (Keys.Control | Keys.F12))
        {
            if (pane.Editor.ReadWorkspaceCaret() is null) return false;
            var query = keys == (Keys.Shift | Keys.F12) ? "references"
                : keys == (Keys.Control | Keys.F12) ? "outline" : "definition";
            ReportCaret(id, pane, "navigation:" + query);
            return true;
        }
        if (keys == (Keys.Control | Keys.Alt | Keys.Down) || keys == (Keys.Control | Keys.Alt | Keys.Up))
        {
            if (!pane.Editor.MoveToWorkspaceOccurrence((keys & Keys.KeyCode) == Keys.Down)) return false;
            DismissCaret(id, pane);
            QueueCaret(id, pane);
            return true;
        }
        if (keys == (Keys.Control | Keys.Space))
        {
            if (pane.Editor.ReadOnly || pane.Editor.ReadWorkspaceCaret(includeLinked: true) is null) return false;
            ReportCaret(id, pane, "explicit");
            return true;
        }
        if (keys == Keys.Escape && (pane.OfferRequested || !pane.LanguageLinked && pane.Popup?.Visible == true))
        {
            DismissCaret(id, pane);
            QueueCaret(id, pane);
            return true;
        }
        if (pane.Popup is { Visible: true } popup && popup.Contains(popup.Index) &&
            CurrentCaret(pane, pane.Editor.WorkspaceRevision, pane.LanguageSequence, pane.OfferRequested))
        {
            if (keys is Keys.Up or Keys.Down)
            {
                popup.MoveSelection(keys == Keys.Down ? 1 : -1);
                PlaceCaretPopup(pane);
                Post(new { channel = Channel, kind = "completionSelected", pane.Page, id,
                    revision = pane.Editor.WorkspaceRevision, sequence = pane.LanguageSequence, index = popup.Index });
                return true;
            }
            if (keys is Keys.Tab or Keys.Enter)
            {
                ChooseCaretRow(id, pane, popup.Index, insert: keys == Keys.Enter);
                return true;
            }
        }
        if ((keys & Keys.KeyCode) is Keys.Left or Keys.Right or Keys.Up or Keys.Down or Keys.Home or Keys.End or Keys.PageUp or Keys.PageDown)
        {
            DismissCaret(id, pane);
            QueueCaret(id, pane);
        }
        return false;
    }

    private async Task RunRoom(Request message, Pane pane)
    {
        using var lifetime = pane.Room!;
        var endpoint = new UriBuilder(core.Source);
        endpoint.Scheme = endpoint.Scheme == "https" ? "wss" : "ws";
        endpoint.Path = "/api/ws";
        endpoint.Fragment = "";
        endpoint.Query = "doc=" + Uri.EscapeDataString("doc:" + message.Document);
        void State(string state)
        {
            if (!lifetime.IsCancellationRequested) Post(new { channel = Channel, kind = "roomState", message.Page, message.Id, state });
        }
        async Task<bool> Authorize(CancellationToken token)
        {
            var reply = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
            pane.PendingAdmission = reply;
            Post(new { channel = Channel, kind = "roomAdmission", message.Page, message.Id, admission = ++pane.AdmissionTicket });
            try { return await reply.Task.WaitAsync(token); }
            finally { pane.PendingAdmission = null; }
        }
        try
        {
            await pane.Editor.RunReplicaRoomAsync(endpoint.Uri, status => State(status switch
            {
                ReplicaRoomState.Synced => "synced", ReplicaRoomState.Connecting => "connecting",
                ReplicaRoomState.Offline => "offline", _ => "failed",
            }), lifetime.Token, Authorize);
        }
        catch (Exception error) when (error is InvalidDataException or InvalidOperationException or WebSocketException or EntryPointNotFoundException)
        { State("failed"); }
        finally { pane.Room = null; }
    }

    private static void Close(Pane pane)
    {
        pane.Room?.Cancel();
        pane.Editor.Dispose();
    }

    private Rectangle PixelBounds(Request message)
    {
        if (!double.IsFinite(message.Scale) || message.Scale is < 0.25 or > 8) return Rectangle.Empty;
        int Pixel(double value, int limit) => (int)Math.Clamp(Math.Round(value * message.Scale), 0, limit);
        var size = view.ClientSize;
        var left = Pixel(message.X, size.Width);
        var top = Pixel(message.Y, size.Height);
        var right = Pixel((double)message.X + message.Width, size.Width);
        var bottom = Pixel((double)message.Y + message.Height, size.Height);
        return Rectangle.FromLTRB(left, top, right, bottom);
    }

    private void Place(HickoryEditor editor, Request message)
    {
        var bounds = PixelBounds(message);
        editor.Visible = bounds.Width > 0 && bounds.Height > 0;
        if (!editor.Visible) return;
        bounds.Offset(view.Location);
        editor.Bounds = bounds;
        editor.BringToFront();
    }

    private void UpdateOcclusion(Pane pane)
    {
        var occlusion = pane.Occlusion;
        var editor = pane.Editor;
        var previous = editor.Region;
        if (occlusion.Width <= 0 || occlusion.Height <= 0)
            editor.Region = null;
        else
        {
            occlusion.Offset(view.Left - editor.Left, view.Top - editor.Top);
            var visible = new Region(editor.ClientRectangle);
            visible.Exclude(occlusion);
            editor.Region = visible;
        }
        previous?.Dispose();
    }

    public bool SaveFocusedPane(Keys keys)
    {
        if (keys != (Keys.Control | Keys.S)) return false;
        foreach (var (id, pane) in panes)
        {
            if (!pane.Editor.ContainsFocus) continue;
            pane.Editor.QueueWorkspaceSave(() =>
            {
                if (panes.TryGetValue(id, out var current) && current == pane)
                    Post(new { channel = Channel, kind = "save", pane.Page, id });
            });
            return true;
        }
        return false;
    }

    public void Clear()
    {
        editorPalette = default;
        pendingOpens.Clear();
        foreach (var pane in panes.Values) Close(pane);
        panes.Clear();
    }

    private void Reply(Request request, bool accepted) =>
        Post(new { channel = Channel, kind = "reply", request.Page, request.Ticket, accepted });

    private void ReplyMinimapDensity(Request request, HickoryEditor.MinimapDensity? density) =>
        Post(new { channel = Channel, kind = "minimapDensity", request.Page, request.Ticket, density });

    private void ReplySelectionCommand(Request request, int epoch) =>
        Post(new { channel = Channel, kind = "selectionCommandReply", request.Page, request.Ticket, epoch });

    private void Post(object message)
    {
        if (!owner.IsDisposed && !view.IsDisposed && isWorkspacePage(core.Source))
            core.PostWebMessageAsJson(JsonSerializer.Serialize(message, Json));
    }

    public const string Script = """
        (() => {
          if (window.top !== window || location.pathname !== '/simple.html' || !window.chrome?.webview) return;
          const transport = window.chrome.webview;
          const channel = 'hickory-source';
          const page = crypto.randomUUID();
          let ticket = 0;
          const replies = new Map();
          function signal() {
            const listeners = new Set();
            return { connect: listener => listeners.add(listener), disconnect: listener => listeners.delete(listener),
              emit: (...args) => listeners.forEach(listener => listener(...args)) };
          }
          const sourceEdited = signal(), sourceBatchEdited = signal(), sourceViewChanged = signal(), historyRequested = signal(), saveRequested = signal(),
            sourceCommandRequested = signal(), sourceFocused = signal(),
            caretLanguageChanged = signal(), caretCompletionSelected = signal(), caretCompletionChosen = signal(),
            sourceHoverChanged = signal(),
            roomEdited = signal(), roomAdmission = signal(), roomState = signal();
          transport.addEventListener('message', ({data}) => {
            if (data?.channel !== channel || data.page !== page) return;
            if (data.kind === 'edit') sourceEdited.emit(data.id, data.baseRevision, data.start, data.end, data.text);
            if (data.kind === 'batchEdit') sourceBatchEdited.emit(data.id, data.baseRevision, data.edits, data.caret);
            if (data.kind === 'sourceView') sourceViewChanged.emit(data.id, data.revision, data.view);
            if (data.kind === 'sourceFocused') sourceFocused.emit(data.id);
            if (data.kind === 'historyRequested') historyRequested.emit(data.id, data.direction);
            if (data.kind === 'sourceCommand') sourceCommandRequested.emit(data.id, data.revision, data.anchor, data.caret, data.command, data.epoch, data.sequence);
            if (data.kind === 'caretLanguage') caretLanguageChanged.emit(data.id, data.revision, data.sequence, data.caret, data.reason, data.typed);
            if (data.kind === 'hoverChanged') sourceHoverChanged.emit(data.id, data.revision, data.ticket, data.offset);
            if (data.kind === 'completionSelected') caretCompletionSelected.emit(data.id, data.revision, data.sequence, data.index);
            if (data.kind === 'completionChosen') caretCompletionChosen.emit(data.id, data.revision, data.sequence, data.index, data.insert);
            if (data.kind === 'save') saveRequested.emit(data.id);
            if (data.kind === 'roomEdit') roomEdited.emit(data.id, data.revision, data.edits);
            if (data.kind === 'roomAdmission') roomAdmission.emit(data.id, data.admission);
            if (data.kind === 'roomState') roomState.emit(data.id, data.state);
            if (data.kind === 'reply') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.accepted === true);
            }
            if (data.kind === 'minimapDensity') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.density);
            }
            if (data.kind === 'selectionCommandReply') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.epoch);
            }
          });
          function send(operation, id, fields = {}, done) {
            const next = ++ticket;
            if (done) replies.set(next, done);
            try { transport.postMessage({ channel, page, operation, id, ticket: next, ...fields }); }
            catch {
              replies.delete(next);
              done?.(false);
            }
          }
          window.hickoryWinFormsSource = Promise.resolve({ sourceEdited, sourceBatchEdited, sourceViewChanged, historyRequested, saveRequested, roomEdited, roomAdmission, roomState,
            sourceCommandRequested, sourceFocused,
            caretLanguageChanged, caretCompletionSelected, caretCompletionChosen, sourceHoverChanged,
            collaboration: __HICKORY_ROOM__,
            setEditorPalette: (text, dark) => send('palette', page, {text, allow: dark}),
            setEditorPaletteWithSemantic: (text, dark, colors) => send('palette', page, {text, allow: dark, colors}),
            openPane: (id, text, caret, readOnly, markdown, done) => send('open', id, {text, caret, readOnly, markdown}, done),
            openRoomPane: (id, document, text, caret, done) => send('openRoom', id, {document, text, caret, markdown: true}, done),
            decideRoomAdmission: (id, admission, allow) => send('admitRoom', id, {admission, allow}),
            replacePane: (id, revision, text, caret, done) => send('replace', id, {revision, text, caret}, done),
            placePane: (id, x, y, width, height) => send('place', id, {x, y, width, height, scale: devicePixelRatio}),
            occludePane: (id, x, y, width, height) => send('occlude', id, {x, y, width, height, scale: devicePixelRatio}),
            readMinimapDensity: (id, revision, samples, done) => send('minimapDensity', id, {revision, width: samples}, done),
            scrollMinimap: (id, revision, line, end) => send('scrollMinimap', id, {revision, caret: line, allow: end}),
            revealPane: (id, revision, anchor, caret, text, done) => send('reveal', id, {revision, anchor, caret, text}, done),
            applyReviewedDraft: (id, revision, anchor, caret, text, done) => send('applyReviewedDraft', id, {revision, anchor, caret, text}, done),
            applyReviewedDraftGroup: (text, done) => send('applyReviewedDraftGroup', page, {text}, done),
            setReadOnly: (id, readOnly) => send('readOnly', id, {readOnly}),
            setSourcePairPath: (id, text) => send('sourcePairPath', id, {text}),
            presentAuthorship: (id, revision, ranges) => send('authorship', id, {revision, ranges}),
            presentSemanticColors: (id, revision, ranges) => send('semanticColors', id, {revision, ranges}),
            presentInlayHints: (id, revision, hints) => send('inlayHints', id, {revision, hints}),
            presentDiagnostics: (id, revision, diagnostics) => send('diagnostics', id, {revision, diagnostics}),
            openFind: id => send('find', id),
            requestSourceCommand: (id, query) => send('requestSourceCommand', id, {query}),
            applySelectionCommand: (id, revision, sequence, anchor, caret, done) => send('applySelectionCommand', id, {revision, sequence, anchor, caret}, done),
            requestCaretCompletion: id => send('requestCompletion', id),
            requestCaretNavigation: (id, query, text) => send('requestNavigation', id, {query, text}),
            presentCaretLanguage: (id, revision, sequence, text) => send('caretLanguage', id, {revision, sequence, text}),
            presentSourceHover: (id, revision, sequence, text) => send('sourceHover', id, {revision, sequence, text}),
            applyCaretCompletion: (id, revision, sequence, text, caret, done) => send('applyCompletion', id, {revision, sequence, text, caret}, done),
            closePane: id => send('close', id)
          });
        })();
        """;
}
#endif
</ui:copy>

<ui:file path="apps/windows-simple/NativeSourceBridge.cs"><ui:paste select="#windows-native-source-bridge"/></ui:file>

Build the Simple Browser entry, the Rust workspace host, and the WinForms app together. The app folder includes the .NET runtime and resolves its workspace host and browser assets relative to its executable. Windows supplies the Evergreen WebView2 Runtime.

<ui:copy id="windows-bundle-layout">
#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

case "$(rustc -vV | sed -n 's/^host: //p')" in
  x86_64-pc-windows-msvc) runtime=win-x64 ;;
  aarch64-pc-windows-msvc) runtime=win-arm64 ;;
  *) echo 'Run just simple-build windows on Windows with the MSVC Rust toolchain and .NET 10 SDK.' >&2; exit 2 ;;
esac

build=target/simple-windows
if [ ! -f apps/web/node_modules/vite/bin/vite.js ] || [ apps/web/package-lock.json -nt apps/web/node_modules ]; then
  npm --prefix apps/web ci
fi
(cd apps/web && node node_modules/vite/bin/vite.js build --config vite.simple.config.ts \
  --outDir ../../target/simple-windows/web --emptyOutDir)
cargo build --locked --target-dir target -p hickory-cli --example simple_dev
publish_args=()
if [ "${HICKORY_WINDOWS_TEST_CDP:-0}" = 1 ]; then
  publish_args+=(-p:HickoryWindowsTestCdp=true)
fi
if [ "${HICKORY_RUST_EDITOR:-0}" = 1 ]; then
  cargo rustc --release --locked --target-dir target -p hick-editor --features ffi,markdown,collaboration --lib --crate-type cdylib
  publish_args+=(-p:HickoryRustEditor=true -p:HickEditorWebView2=true)
fi
dotnet publish apps/windows-simple/HickorySimple.csproj --configuration Release \
  --runtime "$runtime" --self-contained --artifacts-path "$build/dotnet" --output "$build/app" "${publish_args[@]}"
if [ "${HICKORY_RUST_EDITOR:-0}" = 1 ]; then
  cp target/release/hick_editor.dll "$build/app/"
fi
cp target/debug/examples/simple_dev.exe "$build/app/hickory-simple-host.exe"
rm -rf "$build/app/web"
cp -R "$build/web" "$build/app/web"
</ui:copy>

<ui:file path="scripts/build-simple-windows.sh" executable="true"><ui:paste select="#windows-bundle-layout"/></ui:file>

The Windows smoke test opens an exact filename containing spaces, punctuation and Unicode in a real WinForms window. It checks that Files and source appear together, a cross-origin API request is refused, Save writes the guarded edit, generated source stays read-only, and closing the editor window detaches the host.

In native mode, locate the RichEdit field by its accessibility name and send
the ordinary WinForms shortcuts to that field. Ctrl+End must reach the full
Blazor-derived document. The exact saved bytes distinguish a source edit from
an edit confined to the visible RichEdit window.
Cancel a large pending open before its worker finishes. The rejected open
must leave its pane ID available for a new source and must not overwrite
that source when the old worker returns.

With rooms enabled, open a small Markdown file in the same real window. A Yjs
peer reads the first native edit and then inserts before an emoji. Native
Undo must remove only the local edit. Check each result against the room and
compare the final disk bytes, including the peer's text and the original CRLF.

The [shared grouped-editing witness](linux.md#desktop-grouped-editing-smoke)
uses the real WinForms Edit and File menus. UI Automation focuses the
source control before SendKeys delivers typing, Undo and Redo. The optional
`--native-contributor-completion-only` replay uses the same control with a
Markdown copy fragment and a separate open project entry. Build with
`HICKORY_RUST_EDITOR=1` and run that flag with the same setting. Its
Python fixture uses the same projected member and deferred documentation
as the browser and mobile replays. Wait for that contributor's native
viewport and focus it through the guarded reveal action before sending keys.
Keep the project open and wait for its projected Python document to reach
the child provider before switching to the contributor.

The `--native-contributor-signature-only` replay continues from that
completion into a call. A held first-argument answer must leave the
second argument active in the native reading after the draft changes.
The native popup group names the signature and its active parameter for
Windows accessibility.

Use `--native-contributor-occurrences-only` with the installed basedpyright
entry point in `HICKORY_SIMPLE_TEST_PYTHON_PROVIDER` to check shadowing and
native occurrence navigation in the same assembled source.

Use `--native-routed-completion-only` to exercise the shared 40-language
completion fixtures in the standalone Windows editor. Start each route
from its saved file. Native input removes the member, retypes the trigger
and prefix, and accepts the current offer. Both the provider's receipt
and the editor must report the exact request and draft before the replay
checks Undo, Redo, caret, focus, viewport and saved bytes.

Use `--native-navigation-only` to follow definition and references through
the native popup. Use a long source file so Back must restore a nonzero
viewport as well as the original selection. The local provider reads both
saved Python files while the popup stays anchored to the active source.

Use `--native-quick-fix-only` with clangd to follow a diagnostic into
the reviewed source preview. Apply the exact semicolon, then verify
workspace Undo and Redo. Hold a second Apply at native admission, type
into the source and release the old batch. The source must keep the new
input and reject the old review.

Use `--native-rename-only` with basedpyright to rename a declaration and
its importer in two mounted split panes. Check the exact drafts through
workspace Undo and Redo. Hold reviewed batches a second time and type
in each pane in turn. Admission must reject the old pair as a group.
Read the displayed text through Windows UI Automation. A grouped reply
publishes the two drafts together and leaves the individual native edit
signals for input that originated in the editor.

Use `--native-lines-only` to extend a selection backward with Shift+Left.
Move, duplicate, delete, Undo and Redo while checking the direction and
the original CRLF bytes. Retire a held move by moving the native caret.

Use `--native-inline-only` with basedpyright to follow semantic colors,
inlay hints, diagnostics and hover into the mounted source. Toggle the
inlays and compare the actual native pixels. Use the minimap to scroll
to the last declaration and back while the original caret stays put.

For the focused `--native-fence-completion-only` replay, set
`HICKORY_SIMPLE_TEST_PYTHON_PROVIDER` to the basedpyright entry point.
Use the existing Windows source focus, typing and undo helpers. Match
the provider reply to the exact authored caret and check that the
selected member appears in the native popup before accepting it.
Record the active parameter from the mounted accessibility control.
Leave both original Markdown drafts clean so the ordinary window close
can finish.

If the workspace never reaches WebView2, read the visible WinForms status
through UI Automation so the replay reports a host startup error even
before the browser debugger can connect. Include the end of the local
engine log from the disposable workspace before the replay removes it.

For the inlay pixel check, find the visible native source control by process,
RichEdit class and fixture text. Keep that window handle and its screen
rectangle through both toggle operations. The rename replay uses the same
handle reader to observe the two native drafts. Both observations leave the
editor and its source alone.

The dedicated TypeScript import replay uses that same native source observer.
It checks the reviewed edit against the exact dirty draft before and after
workspace history. A new keypress while the review is open must leave the
newer draft in place. The replay then removes only its own typed suffix so
the window can close normally.

<ui:copy id="windows-window-smoke">
import assert from "node:assert/strict";
import { spawn, execFileSync } from "node:child_process";
import { once } from "node:events";
import { mkdtemp, readdir, mkdir, readFile, rm, stat, writeFile } from "node:fs/promises";
import { createRequire } from "node:module";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import { chromium, expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

import { groupedFile, groupedSource, verifyDesktopGroupedEditing } from "./simple-native-grouped-editing.mjs";

async function eventually(probe, label, timeout = 45000) {
  const deadline = Date.now() + timeout;
  while (Date.now() < deadline) {
    const result = await probe();
    if (result) return result;
    await delay(100);
  }
  throw new Error(`Timed out waiting for ${label}.`);
}

const nativeEditor = process.env.HICKORY_RUST_EDITOR === "1";
const nativeGrouped = process.argv.includes("--native-grouped-editing-only");
const nativeContributorSignature = process.argv.includes("--native-contributor-signature-only");
const nativeContributorOccurrences = process.argv.includes("--native-contributor-occurrences-only");
const nativeContributor = nativeContributorSignature || nativeContributorOccurrences ||
  process.argv.includes("--native-contributor-completion-only");
const nativeRouted = process.argv.includes("--native-routed-completion-only");
const nativeFences = process.argv.includes("--native-fence-completion-only");
const nativeNavigation = process.argv.includes("--native-navigation-only");
const nativeQuickFix = process.argv.includes("--native-quick-fix-only");
const nativeImports = process.argv.includes("--native-organize-imports-only");
const nativeRename = process.argv.includes("--native-rename-only");
const nativeLines = process.argv.includes("--native-lines-only");
const nativeInline = process.argv.includes("--native-inline-only");
const focused = [nativeGrouped, nativeContributor, nativeRouted, nativeFences, nativeNavigation,
  nativeQuickFix, nativeImports, nativeRename, nativeLines, nativeInline].filter(Boolean);
const focusedNative = focused.length > 0;
assert.ok(!focusedNative || nativeEditor, "This replay requires the standalone Rust editor.");
assert.ok(focused.length <= 1, "Select one focused native replay.");
const temp = await mkdtemp(join(tmpdir(), "hickory-windows-"));
const workspace = join(temp, "workspace");
await mkdir(workspace);
const contributor = nativeContributorOccurrences ? await contributorOccurrenceFixture()
  : nativeContributor ? contributorFixture("prepare") : null;
const routed = nativeRouted ? routedCompletionFixtures() : nativeFences ? await fenceCompletionFixtures() : null;
const navigation = nativeNavigation ? await navigationFixture() : null;
const quickFix = nativeQuickFix ? await quickFixFixture() : null;
const imports = nativeImports ? await organizeImportsFixture() : null;
const rename = nativeRename ? await renameFixture() : null;
const lines = nativeLines ? { path: "lines.py", source: "top = 1\r\nfirst = '🙂'\r\nsecond = 3\r\nbottom = 4" } : null;
const inline = nativeInline ? await inlineReadingFixture() : null;
const name = contributor?.projectPath ?? (nativeGrouped ? groupedFile : "note + #é.txt");
const source = join(workspace, name);
const groupedPath = join(workspace, groupedFile);
const nativeRoom = !focusedNative && nativeEditor && process.env.HICKORY_RUST_ROOM === "1";
const roomName = "room.md";
const roomSource = join(workspace, roomName);
const roomBaseline = "one 😀\r\nsecond café";
const fixture = contributor ? Buffer.from(contributor.projectSource) : nativeGrouped ? Buffer.from(groupedSource) : nativeEditor
  ? Buffer.from("first line\r\n" + (await readFile("examples/projects/blazor-todos/README.md", "utf8") + "\r\n").repeat(128))
  : Buffer.from("first line\n");
await writeFile(source, fixture);
if (lines) await writeFile(join(workspace, lines.path), lines.source);
if (nativeEditor && !focusedNative) await writeFile(groupedPath, groupedSource);
if (nativeRoom) await writeFile(roomSource, roomBaseline);
await writeFile(join(workspace, "sibling.txt"), "same workspace\n");
await writeFile(join(workspace, "author.md"), [
  '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">',
  '<hick:file path="generated.txt">Generated source',
  "</hick:file>",
  "</hick:doc>",
  "",
].join("\n"));
await writeFile(join(workspace, "generated.txt"), "Generated source\n");

const listener = createServer().listen(0, "127.0.0.1");
await once(listener, "listening");
const debug = listener.address().port;
await new Promise((done, fail) => listener.close(error => error ? fail(error) : done()));
const app = spawn(resolve("target/simple-windows/app/HickorySimple.exe"), [source, "--port", "0"], {
  env: {
    ...process.env,
    HICKORY_STATE_DIR: join(temp, "engine"),
    ...(focusedNative ? { HICKORY_RUST_ROOM: "0" } : {}),
    HICKORY_WINDOWS_TEST_CDP_PORT: String(debug),
    WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${debug}`,
  },
  stdio: "ignore",
});
const stopped = once(app, "exit");
stopped.catch(() => {});
let browser;

function workspaceWindowStatus() {
  if (!app.pid || app.exitCode !== null) return `WinForms exited with code ${app.exitCode}.`;
  try {
    return execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
      $ErrorActionPreference = 'Stop'
      Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
      $automation = [System.Windows.Automation.AutomationElement]::RootElement
      $process = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::ProcessIdProperty, [int]${app.pid})
      $text = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
        [System.Windows.Automation.ControlType]::Text)
      foreach ($root in $automation.FindAll([System.Windows.Automation.TreeScope]::Children, $process)) {
        if ($root.Current.IsOffscreen) { continue }
        $root.Current.Name
        foreach ($element in $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $text)) {
          if (!$element.Current.IsOffscreen) { $element.Current.Name }
        }
      }
    `], { encoding: "utf8", timeout: 10000, windowsHide: true }).trim().split(/\r?\n/).slice(0, 12).join("\n")
      || "WinForms had no visible status.";
  } catch (error) {
    return `Could not read WinForms status: ${error.stderr?.toString().trim() || error.message}`;
  }
}

function sendNativeKeys(keys, { focusEditor = true } = {}) {
  const encodedKeys = Buffer.from(keys, "utf8").toString("base64");
  execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms
    Add-Type -Namespace HickoryReplay -Name Windows -MemberDefinition @'
    [DllImport("user32.dll")]
    public static extern IntPtr GetForegroundWindow();
'@
    $window = Get-Process -Id ${app.pid}
    if ([HickoryReplay.Windows]::GetForegroundWindow() -ne $window.MainWindowHandle) {
      $shell = New-Object -ComObject WScript.Shell
      if (!$shell.AppActivate($window.Id)) { throw 'The WinForms workspace did not take focus.' }
    }
    if (${focusEditor ? "$true" : "$false"}) {
      $root = [System.Windows.Automation.AutomationElement]::FromHandle($window.MainWindowHandle)
      $name = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::NameProperty, 'Source editor')
      $editor = $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $name)
      if ($null -eq $editor -or $editor.Current.ProcessId -ne $window.Id) { throw 'The native source field was not found.' }
      $editor.SetFocus()
    }
    $keys = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('${encodedKeys}'))
    [System.Windows.Forms.SendKeys]::SendWait($keys)
  `], { timeout: 20000, windowsHide: true });
}

async function verifyCanceledOpen(page) {
  const receipt = await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const id = crypto.randomUUID();
    const canceled = new Promise(resolve => {
      bridge.openPane(id, "source café 😀\r\n".repeat(1_200_000), 0, true, false, resolve);
      bridge.closePane(id);
    });
    try {
      const replacement = new Promise(resolve => bridge.openPane(id, "replacement 😀", 0, true, false, resolve));
      return [await canceled, await replacement];
    } finally { bridge.closePane(id); }
  });
  assert.deepEqual(receipt, [false, true], "A canceled open blocked reusing its pane.");
}

async function verifyNativeEditor(page, tree) {
  await verifyCanceledOpen(page);
  const mounted = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(mounted).toBeVisible({ timeout: 25000 });
  await expect(tree.locator('[title="sibling.txt"]')).toBeVisible();
  sendNativeKeys("^{END}x");
  await expect(page.getByTitle("Modified", { exact: true })).toBeVisible();
  assert.ok((await readFile(source)).equals(fixture), "Native typing must only change the draft.");
  sendNativeKeys("^s");
  const expected = Buffer.concat([fixture, Buffer.from("x")]);
  await eventually(async () => (await stat(source)).size === expected.length, "the native guarded save");
  assert.ok((await readFile(source)).equals(expected), "Native Save must append exactly one byte at the real end.");
  await expect(page.getByTitle("Saved", { exact: true })).toBeVisible();
}

function openRoomPeer(address) {
  const require = createRequire(new URL("../apps/web/package.json", import.meta.url));
  const Y = require("yjs");
  const encoding = require("lib0/encoding");
  const decoding = require("lib0/decoding");
  const sync = require("y-protocols/sync");
  const document = new Y.Doc();
  const text = document.getText("source");
  const socket = new WebSocket(address);
  socket.binaryType = "arraybuffer";
  let synced = false, failure;
  const frame = () => {
    const encoder = encoding.createEncoder();
    encoding.writeVarUint(encoder, 0); // Hickory's Yjs channel
    encoding.writeVarUint(encoder, 0); // Yjs sync message
    return encoder;
  };
  const send = encoder => socket.send(encoding.toUint8Array(encoder));
  socket.addEventListener("open", () => {
    const encoder = frame();
    sync.writeSyncStep1(encoder, document);
    send(encoder);
  });
  socket.addEventListener("error", () => { failure = new Error("The Yjs peer connection failed."); });
  socket.addEventListener("message", ({ data }) => {
    try {
      const decoder = decoding.createDecoder(new Uint8Array(data));
      if (decoding.readVarUint(decoder) !== 0) return;
      while (decoding.hasContent(decoder)) {
        if (decoding.readVarUint(decoder) !== 0) return;
        const response = frame();
        const kind = sync.readSyncMessage(decoder, response, document, socket);
        if (kind === sync.messageYjsSyncStep2) synced = true;
        if (encoding.length(response) > 2) send(response);
      }
    } catch (error) {
      failure = error;
    }
  });
  document.on("update", (update, origin) => {
    if (origin === socket) return;
    const encoder = frame();
    sync.writeUpdate(encoder, update);
    send(encoder);
  });
  return {
    text,
    waitFor(expected) {
      return eventually(() => {
        if (failure) throw failure;
        return synced && text.toString() === expected;
      }, "the Yjs peer to read " + JSON.stringify(expected));
    },
    close() {
      socket.close();
      document.destroy();
    },
  };
}

async function verifyNativeRoom(page, tree, endpoint) {
  const room = (await (await fetch(endpoint)).json()).tree.find(file => file.path === roomName);
  assert.ok(room?.doc_id, "The room fixture must have an engine document ID.");
  const address = new URL("/api/ws", endpoint);
  address.protocol = "ws:";
  address.searchParams.set("doc", "doc:" + room.doc_id);
  const peer = openRoomPeer(address);
  try {
    await tree.locator('[title="room.md"]').click();
    const saved = page.getByTitle("Live room · saved", { exact: true });
    await expect(saved).toBeVisible({ timeout: 25000 });
    await peer.waitFor(roomBaseline);
    sendNativeKeys("^{END}x");
    await peer.waitFor(roomBaseline + "x");
    await expect(saved).toBeVisible();

    const merged = roomBaseline.replace("😀", "é😀");
    await page.evaluate(async () => {
      const bridge = await window.hickoryWinFormsSource;
      bridge.roomEdited.connect((_id, _revision, edits) => {
        if (edits.some(edit => edit.start === 4 && edit.end === 4 && edit.text === "é"))
          document.documentElement.dataset.nativePeerEdit = "applied";
      });
    });
    peer.text.insert(4, "é");
    await expect(page.locator("html")).toHaveAttribute("data-native-peer-edit", "applied");
    await expect(saved).toBeVisible();

    sendNativeKeys("^z");
    await peer.waitFor(merged);
    await eventually(async () => (await readFile(roomSource)).equals(Buffer.from(merged)), "the merged room bytes");
    await expect(saved).toBeVisible();
  } finally {
    peer.close();
  }
}

</ui:copy>

In the contributor replay, subscribe before switching files so the
native source owner can be separated from the open project entry. Observe
edits and selection through the source bridge while typing through
RichEdit. The provider receipt identifies the projected Python request
and checks both saved Markdown files and the virtual output. Wait
until the deferred reply actually reaches WebView2 before checking the
selected native row. The committed punctuation must reach caret language
services as typing so the child provider's trigger can start completion.
The keyboard driver leaves an already active window alone. Verify Down
through the native popup's selection event before waiting for documentation.
The bridge must return the opened contributor's exact
workspace URI in diagnostic publications. On failure, record both supported
completion request shapes and the labels or error the browser received.

The occurrence replay opens a copy-only contributor and uses basedpyright on
the assembled file. It holds the outer highlight reply at the WebSocket
boundary, verifies the inner binding at the native editor, then releases the
old reply. Next and Previous Occurrence use hardware keys in the mounted
field, so a logged bridge packet alone cannot satisfy the replay.

<ui:copy id="windows-contributor-completion">
async function contributorOccurrenceFixture() {
  const provider = process.env.HICKORY_SIMPLE_TEST_PYTHON_PROVIDER;
  assert.ok(provider && (await stat(provider)).isFile(), "Set HICKORY_SIMPLE_TEST_PYTHON_PROVIDER to the basedpyright entry point.");
  const path = "chapter%#.md";
  const projectPath = "project.md";
  const neighbor = "neighbor.md";
  const output = "reader.py";
  const opening = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n';
  const source = opening + '# Café 🐝\n<h:copy id="main">\n' +
    'total = 0\ntotal += 1\nnote = "total"  # total\ndef inner():\n' +
    '    total = 2\n    return total\nprint(total)\n</h:copy>\n</h:doc>\n';
  const neighborSource = opening + '<h:copy id="neighbor">\nneighbor = total\n</h:copy>\n</h:doc>\n';
  const projectSource = opening + `<h:project sources="${path} ${neighbor}"/>\n` +
    `<h:file path="${output}"><h:paste select="#main"/><h:paste select="#neighbor"/></h:file>\n</h:doc>\n`;
  await writeFile(join(workspace, path), source);
  await writeFile(join(workspace, neighbor), neighborSource);
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { python: { command: [process.execPath, resolve(provider), "--stdio"] } },
  }));
  return { path, projectPath, projectSource, source, neighbor, neighborSource, output };
}

async function holdOuterOccurrenceReply(page, path) {
  const hold = { armed: false, release: null };
  const uri = "hick:///" + encodeURIComponent(path);
  const frame = message => typeof message !== "string" && message[0] === 2
    ? JSON.parse(message.subarray(1).toString()) : null;
  await page.routeWebSocket(/\/api\/ws(?:\?|$)/, route => {
    const server = route.connectToServer();
    let pending;
    route.onMessage(message => {
      const request = frame(message);
      if (hold.armed && request?.method === "textDocument/documentHighlight" &&
          request.params.textDocument.uri === uri && request.params.position.line === 3) {
        hold.armed = false;
        pending = request.id;
      }
      server.send(message);
    });
    server.onMessage(message => {
      const reply = frame(message);
      if (pending !== undefined && reply?.id === pending) {
        pending = undefined;
        hold.release = () => {
          route.send(message);
          return reply.result;
        };
      } else route.send(message);
    });
  });
  return hold;
}

async function verifyContributorOccurrences(page, pane, traced, profile, id, revision, hold) {
  const bounds = await pane.boundingBox();
  const lines = profile.source.split("\n");
  const mark = (line, column, kind) => {
    const from = lines.slice(0, line).join("\n").length + 1 + column;
    return { from, to: from + 5, kind };
  };
  const outer = [mark(3, 0, 3), mark(4, 0, 3), mark(9, 6, 2)];
  const inner = [mark(7, 4, 3), mark(8, 11, 2)];
  const viewport = async () => (await traced()).views.findLast(view => view.id === id);
  const expectCaret = offset => expect.poll(async () => {
    const state = await viewport();
    return [state?.anchor, state?.caret];
  }).toEqual([offset, offset]);
  const select = async offset => {
    assert.equal(await page.evaluate(async ({ id, revision, offset }) => {
      const bridge = await window.hickoryWinFormsSource;
      return new Promise(resolve => bridge.revealPane(id, revision, offset, offset, "", resolve));
    }, { id, revision, offset }), true);
    await expectCaret(offset);
  };
  const currentMarks = async () => (await traced()).packets
    .findLast(packet => packet.id === id && packet.data.occurrences)?.data.occurrences;
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  // The first request can beat the child's first open. The native host
  // suppresses duplicate caret reports, so a retry needs a real move.
  await eventually(async () => {
    if ((await viewport())?.caret === outer[0].from) {
      await select(outer[0].from + 1);
    }
    await select(outer[0].from);
    for (let attempt = 0; attempt < 14; attempt++) {
      if (JSON.stringify(await currentMarks()) === JSON.stringify(outer)) return true;
      await delay(200);
    }
  }, "the outer binding's exact native ranges");
  const startingViewport = await viewport();
  key("^%{DOWN}");
  await expectCaret(outer[1].from);
  await expect.poll(currentMarks).toEqual(outer);
  key("^%{UP}");
  await expectCaret(outer[0].from);
  await expect.poll(currentMarks).toEqual(outer);

  hold.armed = true;
  await select(outer[0].from + 1);
  const release = await eventually(() => hold.release, "the held outer occurrence reply");
  await select(inner[0].from);
  await expect.poll(currentMarks).toEqual(inner);
  assert.equal(release()?.length, outer.length);
  await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
  assert.deepEqual(await currentMarks(), inner);
  key("^%{DOWN}");
  await expectCaret(inner[1].from);
  assert.deepEqual(await pane.boundingBox(), bounds);
  const lastViewport = await viewport();
  assert.ok(Number.isSafeInteger(lastViewport.firstVisible));
  assert.equal(lastViewport.firstVisible, startingViewport.firstVisible);
  assert.equal(lastViewport.horizontal, startingViewport.horizontal);
  assert.equal((await traced()).focus, id);
  assert.deepEqual((await traced()).edits, []);
  for (const [path, text] of [[profile.path, profile.source], [profile.projectPath, profile.projectSource],
    [profile.neighbor, profile.neighborSource]]) {
    assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(text)));
  }
  assert.equal(await stat(join(workspace, profile.output)).then(() => true, () => false), false);
  console.log("WinForms contributor occurrence receipt", JSON.stringify({ outer, inner, bounds,
    firstVisibleRow: lastViewport.firstVisible, finalCaret: inner[1].from,
    heldOuterReplyDidNotReplaceInnerMarks: true }));
}

function contributorFixture(action) {
  const program = `
import json
import runpy
import sys
from pathlib import Path

fixtures = runpy.run_path(sys.argv[1])
folder = Path(sys.argv[2])
root = folder / "workspace"
if sys.argv[3] == "prepare":
    cases, servers, _ = fixtures["authored_completion_fixtures"](
        root, folder, "contributor", ascii_only=True, call=sys.argv[4] == "signature")
    (root / ".hick-lsp.json").write_text(json.dumps({"servers": servers}), encoding="utf-8")
    result = cases["python"]
else:
    case = json.loads((folder / "authored-routes.json").read_text(encoding="utf-8"))["python"]
    wire = [json.loads(line) for line in (folder / "routes.jsonl").read_text(encoding="utf-8").splitlines()]
    result = {
        "opened": fixtures["verify_routed_receipt"](root, "python", case, wire),
        "documentation": fixtures["verify_documentation_reply_order"](wire),
    }
print(json.dumps(result))
`;
  return JSON.parse(execFileSync(process.env.HICKORY_SIMPLE_TEST_PYTHON ?? "python",
    ["-c", program, resolve("scripts/test-source-completion-browser.py"), temp, action,
      nativeContributorSignature ? "signature" : "completion"],
    { encoding: "utf8", timeout: 20000 }));
}

function routedCompletionFixtures() {
  const program = `
import json
import runpy
import sys
from pathlib import Path

fixtures = runpy.run_path(sys.argv[1])
folder = Path(sys.argv[2])
root = folder / "workspace"
cases, servers, _ = fixtures["routed_fixtures"](root, folder)
(root / ".hick-lsp.json").write_text(json.dumps({"servers": servers}), encoding="utf-8")
print(json.dumps(cases))
`;
  return JSON.parse(execFileSync(process.env.HICKORY_SIMPLE_TEST_PYTHON ?? "python",
    ["-c", program, resolve("scripts/test-source-completion-browser.py"), temp],
    { encoding: "utf8", timeout: 20000 }));
}

async function watchNativeSources(page, contributorSource = null) {
  await page.evaluate(async contributor => {
    const bridge = await window.hickoryWinFormsSource;
    const trace = window.winContributor = { opens: [], edits: [], views: [], packets: [], carets: [], selections: [] };
    const open = bridge.openPane.bind(bridge);
    bridge.openPane = (id, text, ...args) => {
      trace.opens.push({ id, text });
      if (text === contributor) trace.contributor = id;
      return open(id, text, ...args);
    };
    const present = bridge.presentCaretLanguage.bind(bridge);
    bridge.presentCaretLanguage = (id, revision, sequence, text) => {
      trace.packets.push({ id, revision, sequence, data: JSON.parse(text) });
      return present(id, revision, sequence, text);
    };
    bridge.sourceFocused.connect(id => { trace.focus = id; });
    bridge.sourceEdited.connect((id, _revision, start, end, text) => trace.edits.push({ id, edits: [{ start, end, text }] }));
    bridge.sourceBatchEdited.connect((id, _revision, edits) => trace.edits.push({ id, edits }));
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.caretLanguageChanged.connect((id, revision, sequence, caret, reason, typed) => {
      trace.carets.push({ id, revision, sequence, caret, reason, typed });
    });
    bridge.caretCompletionSelected.connect((id, revision, sequence, index) => {
      trace.selections.push({ id, revision, sequence, index });
    });
  }, contributorSource);
  return () => page.evaluate(() => window.winContributor);
}

function nativeSourceState(reading, id, original) {
  let source = original;
  for (const row of reading.edits.filter(row => row.id === id)) {
    for (const { start, end, text } of [...row.edits].reverse()) {
      source = source.slice(0, start) + text + source.slice(end);
    }
  }
  const view = reading.views.findLast(view => view.id === id);
  return { source, selection: view ? [view.anchor, view.caret] : null, focus: reading.focus };
}

async function revealNativeCaret(page, id, revision, caret, anchor = caret) {
  return page.evaluate(async ({ id, revision, caret, anchor }) => {
    const bridge = await window.hickoryWinFormsSource;
    return new Promise(resolve => bridge.revealPane(id, revision, anchor, caret, "", resolve));
  }, { id, revision, caret, anchor });
}

async function organizeImportsFixture() {
  const fixture = JSON.parse(execFileSync(process.env.HICKORY_SIMPLE_TEST_PYTHON ?? "python",
    ["-c", "import json, runpy; print(json.dumps(runpy.run_path('scripts/test-provider-refactor-host.py')['IMPORT_ORGANIZATION']))"],
    { encoding: "utf8", timeout: 20000 }));
  const tools = resolve(process.env.HICKORY_REFACTOR_TOOLS ?? "target/refactor-provider/node_modules");
  for (const [name, version] of [["typescript-language-server", "6.1.0"], ["typescript", "6.0.3"]]) {
    assert.equal(JSON.parse(await readFile(join(tools, name, "package.json"), "utf8")).version, version);
  }
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { typescript: { command: [process.execPath, join(tools, "typescript-language-server/lib/cli.mjs"), "--stdio"] } },
  }));
  await writeFile(join(workspace, "library.ts"), "export const unused = 99;\nexport const useful = 41;\nexport const zebra = 42;\n");
  await writeFile(join(workspace, "tsconfig.json"), '{"compilerOptions":{"strict":true,"target":"ES2022"}}');
  const padded = fixture.source + "// viewport padding\n".repeat(100);
  await writeFile(join(workspace, fixture.path), padded);
  return { ...fixture, source: padded, compiler: join(tools, "typescript/lib/tsc.js") };
}

async function configurePythonProvider() {
  const provider = process.env.HICKORY_SIMPLE_TEST_PYTHON_PROVIDER;
  assert.ok(provider && (await stat(provider)).isFile(),
    "Set HICKORY_SIMPLE_TEST_PYTHON_PROVIDER to the basedpyright entry point.");
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { python: { command: [process.execPath, resolve(provider), "--stdio"] } },
  }));
}

async function navigationFixture() {
  await configurePythonProvider();
  const origin = {
    path: "navigation.py",
    source: "from semantic_target import value\n" +
      Array.from({ length: 85 }, (_, index) => `# retained line ${index + 1}\n`).join("") + "print(value)\n",
  };
  const target = { path: "semantic_target.py", source: "prefix = 0; value = 42\n" };
  for (const file of [origin, target]) await writeFile(join(workspace, file.path), file.source);
  return { origin, target };
}

async function renameFixture() {
  await configurePythonProvider();
  const files = [
    { path: "renamea.py", source: "value = 42\n" },
    { path: "renameb.py", source: "from renamea import value\nprint(value)\n" },
  ];
  for (const file of files) await writeFile(join(workspace, file.path), file.source);
  return files;
}

async function inlineReadingFixture() {
  await configurePythonProvider();
  const source = [
    "class Book:",
    "    def checkout(self, amount: int) -> int:",
    '        """Return the selected quantity."""',
    "        return amount",
    "",
    "book = Book()",
    "value: str = book.checkout(2)",
    'print(book.checkout(1), ")")',
    'cost: int = "wrong"',
    ...Array.from({ length: 85 }, (_, index) => "# Retained row " + index),
    "def footer():",
    "    return book",
    "",
  ].join("\n");
  const path = "reading.py";
  await writeFile(join(workspace, path), source);
  return { path, source };
}

function nativeInlayPixels({ left, top, width, height }) {
  assert.ok(height >= 230 && width - 36 >= 180, "The editor cannot fit the inlay witness.");
  // Read only the disposable editor's source rows. Excluding the name,
  // toolbar and first text rows avoids caret blink during comparison.
  return execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName System.Drawing
    $size = [System.Drawing.Size]::new(${width - 36}, 170)
    $bitmap = [System.Drawing.Bitmap]::new($size.Width, $size.Height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $bytes = [IO.MemoryStream]::new()
    $sha256 = [Security.Cryptography.SHA256]::Create()
    try {
      $graphics.CopyFromScreen(${left + 16}, ${top + 58}, 0, 0, $size)
      $bitmap.Save($bytes, [System.Drawing.Imaging.ImageFormat]::Png)
      [BitConverter]::ToString($sha256.ComputeHash($bytes.ToArray()))
    } finally {
      $sha256.Dispose()
      $bytes.Dispose()
      $graphics.Dispose()
      $bitmap.Dispose()
    }
  `], { encoding: "utf8", timeout: 12000, windowsHide: true }).trim();
}

async function verifyNativeInlineReading(page, tree, { path, source }, reports) {
  page.on("websocket", socket => socket.on("framereceived", ({payload}) => {
    if (!Buffer.isBuffer(payload) || payload[0] !== 2) return;
    const frame = JSON.parse(payload.subarray(1).toString());
    if (frame.method !== "textDocument/publishDiagnostics" ||
        !frame.params.uri.endsWith("/" + encodeURIComponent(path))) return;
    reports.push(frame.params.diagnostics.map(row => ({
      range: row.range, sourceHash: row.data?.hickory?.source_hash,
    })));
  }));
  await page.reload();
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const minimap = page.getByRole("navigation", { name: "Document minimap" });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const trace = window.winInline = { colors: [], hints: [], diagnostics: [], hover: [] };
    for (const [name, kind] of [
      ["presentSemanticColors", "colors"], ["presentInlayHints", "hints"],
      ["presentDiagnostics", "diagnostics"], ["presentSourceHover", "hover"],
    ]) {
      const paint = bridge[name].bind(bridge);
      bridge[name] = (id, revision, ...payload) => {
        trace[kind].push({ id, revision, payload });
        return paint(id, revision, ...payload);
      };
    }
  });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible();
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(row => row.text === source);
    return opened && reading.views.findLast(row => row.id === opened.id);
  }, "native inline source viewport");
  const { id, revision } = mounted;
  const bounds = await pane.boundingBox();
  const view = async () => (await trace()).views.findLast(row => row.id === id && row.revision === revision);
  const observe = (kind, accepts) => eventually(async () => {
    const rows = await page.evaluate(kind => window.winInline[kind], kind);
    return rows.findLast(row => row.id === id && row.revision === revision && accepts(row.payload));
  }, kind + " for the exact native source");
  const colors = await observe("colors", ([ranges]) => ranges.some(([from, to]) => from === 6 && to === 10));
  const wrong = source.indexOf('"wrong"');
  const diagnostics = await observe("diagnostics", ([rows]) => rows.some(row =>
    row.from === wrong && row.to === wrong + '"wrong"'.length));
  const hasHints = ([hints]) => hints.some(row => row.label.includes(": Book")) &&
    hints.some(row => row.label.includes("amount="));
  const hints = await observe("hints", hasHints);
  assert.equal(await revealNativeCaret(page, id, revision, 0), true);
  const nativeField = await eventually(
    () => readNativeSourceFields().find(field => field.text === source.trimEnd()),
    "visible native source control for the inline fixture",
  );
  const pixels = () => nativeInlayPixels(nativeField);
  const shown = pixels();
  async function toggleHints(enabled) {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    const toggle = page.getByRole("checkbox", { name: "Show inlay hints" });
    await toggle.setChecked(enabled);
    await page.keyboard.press("Escape");
    await expect(toggle).toBeHidden();
    await expect.poll(async () => {
      const rows = await page.evaluate(() => window.winInline.hints);
      return rows.findLast(row => row.id === id && row.revision === revision)?.payload[0].length > 0;
    }).toBe(enabled);
  }
  await toggleHints(false);
  await expect.poll(pixels, { timeout: 10000 }).not.toBe(shown);
  await toggleHints(true);
  await expect.poll(pixels, { timeout: 10000 }).toBe(shown);
  assert.deepEqual(readNativeSourceFields([nativeField.handle]), [nativeField]);

  const opener = source.indexOf("print(") + "print".length;
  assert.equal(await revealNativeCaret(page, id, revision, opener), true);
  const delimiter = await eventually(async () => (await trace()).packets.findLast(row => row.id === id &&
    row.revision === revision && row.data.delimiters?.some(([from]) => from === opener)), "native delimiter pair");
  assert.deepEqual(delimiter.data.delimiters, [[opener, opener + 1, 1],
    [source.indexOf("\n", opener) - 1, source.indexOf("\n", opener), 1]]);
  const caret = source.indexOf("book.checkout") + "book.".length + 2;
  assert.equal(await revealNativeCaret(page, id, revision, caret), true);
  sendNativeKeys("+{F1}", { focusEditor: false });
  const hover = await observe("hover", ([, text]) => text.includes("checkout") && text.includes("Return the selected quantity."));
  await expect.poll(async () => (await view()).caret).toBe(caret);
  const lastDeclaration = source.slice(0, source.indexOf("def footer")).split("\n").length - 1;
  await expect.poll(async () => (await minimap.getAttribute("data-landmarks")).split(",").map(Number))
    .toContain(lastDeclaration);
  await minimap.press("End");
  await expect.poll(async () => (await view()).lastVisible).toBeGreaterThanOrEqual(lastDeclaration);
  assert.ok((await view()).firstVisible > 0);
  assert.equal((await view()).caret, caret);
  await minimap.press("Home");
  await expect.poll(async () => (await view()).firstVisible).toBe(0);
  assert.equal((await view()).caret, caret);
  assert.deepEqual(await pane.boundingBox(), bounds);
  assert.deepEqual((await trace()).edits, []);
  assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
  console.log("WinForms native inline reading receipt", JSON.stringify({
    book: colors.payload[0].find(([from, to]) => from === 6 && to === 10),
    hints: hints.payload[0], diagnostics: diagnostics.payload[0], delimiters: delimiter.data.delimiters,
    hover: hover.payload[1], caret, lastDeclaration, bounds, inlayPixelsRestored: true,
  }));
}

async function verifyNativeLines(page, tree, { path, source }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const apply = bridge.applyReviewedDraft.bind(bridge);
    const line = window.winLines = { hold: false };
    bridge.applyReviewedDraft = (id, revision, anchor, caret, text, done) => {
      const send = () => apply(id, revision, anchor, caret, text, accepted => {
        if (line.hold) line.acknowledged = accepted;
        done(accepted);
      });
      if (line.hold) line.release = send;
      else send();
    };
  });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(row => row.text === source);
    return opened && reading.views.findLast(row => row.id === opened.id);
  }, "native line editor");
  const { id, revision } = mounted;
  const frame = await pane.boundingBox();
  const [top, first, second, bottom] = source.split("\r\n");
  const compose = (...rows) => rows.join("\r\n");
  const secondAt = source.indexOf(second);
  const movedAt = top.length + 2;
  const duplicateAt = secondAt + second.length + 2;
  const duplicated = compose(top, first, second, second, bottom);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const states = [];
  async function expectState(text, anchor, caret) {
    await expect.poll(async () => nativeSourceState(await trace(), id, source))
      .toEqual({ source: text, selection: [anchor, caret], focus: id });
    states.push({ text, anchor, caret });
  }
  assert.equal(await revealNativeCaret(page, id, revision, secondAt + 6), true);
  key("+{LEFT 5}");
  await expectState(source, secondAt + 6, secondAt + 1);
  key("%{UP}");
  await expectState(compose(top, second, first, bottom), movedAt + 6, movedAt + 1);
  key("%{DOWN}");
  await expectState(source, secondAt + 6, secondAt + 1);
  await page.locator("nav").getByText("Edit", { exact: true }).click();
  await page.getByRole("button", { name: "Duplicate lines", exact: true }).click();
  await expectState(duplicated, duplicateAt + 6, duplicateAt + 1);
  key("^+k");
  await expectState(source, duplicateAt, duplicateAt);
  key("^z");
  await expectState(duplicated, duplicateAt + 6, duplicateAt + 1);
  key("^+z");
  await expectState(source, duplicateAt, duplicateAt);

  await page.evaluate(() => { window.winLines.hold = true; });
  const before = (await trace()).edits.length;
  key("%{UP}");
  await eventually(() => page.evaluate(() => typeof window.winLines.release === "function"), "held native line move");
  key("^{HOME}");
  await expectState(source, 0, 0);
  await page.evaluate(() => window.winLines.release());
  await expect.poll(() => page.evaluate(() => window.winLines.acknowledged)).toBe(false);
  assert.equal((await trace()).edits.length, before);
  assert.deepEqual(await pane.boundingBox(), frame);
  assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
  console.log("WinForms native line commands receipt", JSON.stringify({ states, frame, obsoleteMoveRefused: true }));
}

async function verifyNativeRename(page, tree, files) {
  const host = ".simple-rust-source-host";
  const dialog = page.getByRole("dialog", { name: "Workspace change preview" });
  await expect(page.locator(host)).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const review = window.winRename = { batches: [] };
    const apply = bridge.applyReviewedDraftGroup.bind(bridge);
    bridge.applyReviewedDraftGroup = (text, done) => {
      const batch = { drafts: JSON.parse(text) };
      review.batches.push(batch);
      const send = () => apply(text, accepted => {
        batch.accepted = accepted;
        done(accepted);
      });
      if (review.hold) review.release = send;
      else send();
    };
  });
  const batches = () => page.evaluate(() => window.winRename.batches);
  const tab = file => page.getByRole("tab").filter({ hasText: file.path });
  const [owner, peer] = files;
  for (const file of files) {
    await tree.getByTitle(file.path, { exact: true }).click();
    await expect(tab(file)).toHaveAttribute("aria-selected", "true");
  }
  // Drop the declaration tab at the right edge of the existing group.
  // Both native fields must stay mounted throughout admission.
  await tab(owner).evaluate(element => {
    const target = element.closest("section.group").querySelector('[role="tabpanel"]');
    const dataTransfer = new DataTransfer();
    element.closest(".tab").dispatchEvent(new DragEvent("dragstart", { bubbles: true, dataTransfer }));
    const bounds = target.getBoundingClientRect();
    target.dispatchEvent(new DragEvent("drop", { bubbles: true, dataTransfer,
      clientX: bounds.right - 1, clientY: bounds.top + bounds.height / 2 }));
  });
  await expect(page.locator(host)).toHaveCount(2);
  const pane = file => page.locator("section.group").filter({ has: tab(file) }).locator(host);
  const bounds = {};
  const views = {};
  for (const file of files) {
    await expect(pane(file)).toBeVisible();
    bounds[file.path] = await pane(file).boundingBox();
    views[file.path] = await eventually(async () => {
      const reading = await trace();
      const opened = reading.opens.findLast(row => row.text === file.source);
      return opened && reading.views.findLast(row => row.id === opened.id);
    }, file.path + " mounted native viewport");
  }
  const view = async file => (await trace()).views.findLast(row => row.id === views[file.path].id);
  const nativeOrder = [...files].sort((left, right) => bounds[left.path].x - bounds[right.path].x);
  // Capture native window handles before opening the review. Reading a
  // RichEdit window leaves the current selection and focus alone.
  const nativeHandles = await eventually(() => {
    const handles = readNativeSourceFields().map(row => row.handle);
    return handles.length === files.length && handles.every(handle => handle !== 0) && handles;
  }, "two native source fields before review");
  const expectDrafts = drafts => expect.poll(
    () => readNativeSourceFields(nativeHandles).map(row => row.text), { timeout: 15000 },
  ).toEqual(nativeOrder.map(file => drafts[files.indexOf(file)].replace(/\n+$/, "")));
  const editCommand = async name => {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    await page.getByRole("button", { name, exact: true }).click();
  };
  const close = async () => {
    await dialog.getByRole("button", { name: "Close change preview" }).click();
    await expect(dialog).toBeHidden();
  };
  const applyButton = dialog.getByRole("button", { name: "Apply to source drafts" });
  const focusAt = async (file, offset) => {
    const { id, revision } = await view(file);
    assert.equal(await revealNativeCaret(page, id, revision, offset), true);
    await expect.poll(async () => {
      const state = nativeSourceState(await trace(), id, file.source);
      return { focus: state.focus, selection: state.selection };
    }).toEqual({ focus: id, selection: [offset, offset] });
  };
  const originals = files.map(file => file.source);
  const renamed = originals.map(source => source.replaceAll("value", "quantity"));
  await expectDrafts(originals);
  async function prepare(name) {
    await tab(owner).click();
    await focusAt(owner, 1);
    await editCommand("Rename symbol");
    await dialog.getByRole("textbox", { name: "New symbol name" }).fill(name);
    await dialog.getByRole("button", { name: "Prepare rename" }).click();
    await expect(applyButton).toBeVisible({ timeout: 20000 });
    const choices = await dialog.getByRole("combobox", { name: "Preview source file" })
      .locator("option").allTextContents();
    assert.deepEqual(choices.sort(), files.map(file => file.path).sort());
  }
  async function history(direction, expected) {
    await editCommand(direction + " workspace change");
    await expect(dialog.getByRole("status")).toContainText(`Workspace ${direction.toLowerCase()} applied to 2 drafts`);
    await expectDrafts(expected);
    await close();
  }
  await prepare("quantity");
  await applyButton.click();
  await expect(dialog.getByRole("status")).toContainText("Applied 2 source drafts");
  await expectDrafts(renamed);
  const applied = (await batches()).at(-1);
  assert.equal(applied.accepted, true);
  assert.equal(applied.drafts.length, 2);
  for (const draft of applied.drafts) {
    await expect.poll(async () => (await trace()).views.findLast(row => row.id === draft.id)?.revision)
      .toBe(draft.revision + 1);
  }
  await close();
  await history("Undo", originals);
  await history("Redo", renamed);
  await history("Undo", originals);
  const refused = [];
  for (const file of [peer, owner]) {
    await prepare("retired");
    await page.evaluate(() => { window.winRename.hold = true; window.winRename.release = null; });
    await applyButton.click();
    await eventually(() => page.evaluate(() => typeof window.winRename.release === "function"),
      "held two-pane rename");
    const baseline = await Promise.all(files.map(view));
    const offset = file.source.length;
    await focusAt(file, offset);
    sendNativeKeys(" ", { focusEditor: false });
    const newer = files.map(entry => entry === file ? entry.source + " " : entry.source);
    await expectDrafts(newer);
    await page.evaluate(() => { window.winRename.hold = false; window.winRename.release(); });
    await expect(dialog.getByRole("status")).toContainText("native source revision, selection or composition changed");
    await expectDrafts(newer);
    const rejected = (await batches()).at(-1);
    assert.equal(rejected.drafts.length, 2);
    assert.equal(rejected.accepted, false);
    for (const [index, entry] of files.entries()) {
      assert.equal((await view(entry)).revision, baseline[index].revision + (entry === file ? 1 : 0));
    }
    refused.push(file.path);
    await close();
    await focusAt(file, offset + 1);
    sendNativeKeys("^z", { focusEditor: false });
    await expectDrafts(originals);
  }
  for (const file of files) {
    assert.deepEqual(await pane(file).boundingBox(), bounds[file.path]);
    assert.ok((await readFile(join(workspace, file.path))).equals(Buffer.from(file.source)));
  }
  console.log("WinForms native rename receipt", JSON.stringify({
    files: files.map(file => file.path), renamed, refused, bounds, savedBytesPreserved: true,
  }));
}

function readNativeSourceFields(handles = []) {
  const json = execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class SourceFields {
    public sealed class Field {
        public long handle { get; set; }
        public int left { get; set; }
        public int top { get; set; }
        public int width { get; set; }
        public int height { get; set; }
        public string text { get; set; }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Bounds { public int Left, Top, Right, Bottom; }
    private delegate bool Visit(IntPtr window, IntPtr context);
    [DllImport("user32.dll")] private static extern bool EnumChildWindows(IntPtr parent, Visit visit, IntPtr context);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] private static extern bool GetWindowRect(IntPtr window, out Bounds bounds);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassName(IntPtr window, StringBuilder name, int capacity);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr SendMessageTimeout(IntPtr window, uint message, IntPtr capacity,
        StringBuilder text, uint flags, uint timeout, out IntPtr copied);

    private static Field Read(IntPtr window, uint process) {
        uint owner;
        Bounds bounds;
        var name = new StringBuilder(256);
        if (!IsWindowVisible(window) || GetWindowThreadProcessId(window, out owner) == 0 ||
            owner != process || !GetWindowRect(window, out bounds) ||
            bounds.Right - bounds.Left < 160 || bounds.Bottom - bounds.Top < 120 ||
            GetClassName(window, name, name.Capacity) == 0 ||
            name.ToString().IndexOf("RichEdit", StringComparison.OrdinalIgnoreCase) < 0) return null;
        var text = new StringBuilder(8192);
        IntPtr copied;
        const uint getText = 0x000D;
        const uint abortIfHung = 0x0002;
        if (SendMessageTimeout(window, getText, new IntPtr(text.Capacity), text, abortIfHung, 1000, out copied)
            == IntPtr.Zero) return null;
        return new Field {
            handle = window.ToInt64(), left = bounds.Left, top = bounds.Top,
            width = bounds.Right - bounds.Left, height = bounds.Bottom - bounds.Top, text = text.ToString()
        };
    }

    public static Field[] Read(IntPtr parent, uint process, long[] handles) {
        var fields = new List<Field>();
        if (handles.Length == 0) {
            EnumChildWindows(parent, (window, context) => {
                var field = Read(window, process);
                if (field != null) fields.Add(field);
                return true;
            }, IntPtr.Zero);
            fields.Sort((left, right) => left.left.CompareTo(right.left));
        } else {
            foreach (long handle in handles) {
                var field = Read(new IntPtr(handle), process);
                if (field != null) fields.Add(field);
            }
        }
        return fields.ToArray();
    }
}
'@
    $window = Get-Process -Id ${app.pid}
    $fields = [SourceFields]::Read($window.MainWindowHandle, [uint32]$window.Id, [long[]]@(${handles.join(",")}))
    ConvertTo-Json -Compress -InputObject @($fields)
  `], { encoding: "utf8", timeout: 12000, windowsHide: true });
  // RichEdit normalizes line breaks in its display control. Saved bytes
  // and exact authored edit offsets have independent assertions.
  return JSON.parse(json).map(({ text, ...field }) => ({
    ...field, text: text.replace(/\r\n?/g, "\n").replace(/\n+$/, ""),
  }));
}

async function quickFixFixture() {
  const provider = process.env.HICKORY_SIMPLE_TEST_CLANGD;
  assert.ok(provider && (await stat(provider)).isFile(), "Set HICKORY_SIMPLE_TEST_CLANGD to the clangd executable.");
  const file = { path: "problem.cpp", source: "int first() {\n    return 1\n}\n" };
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { cpp: { command: [resolve(provider), "--background-index=false", "--log=error"] } },
  }));
  await writeFile(join(workspace, file.path), file.source);
  return file;
}

async function verifyNativeQuickFix(page, tree, { path, source }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const dialog = page.getByRole("dialog", { name: "Workspace change preview" });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const review = window.winQuickFix = { diagnostics: [], admissions: [] };
    const diagnostics = bridge.presentDiagnostics.bind(bridge);
    bridge.presentDiagnostics = (id, revision, rows) => {
      review.diagnostics.push({ id, revision, rows });
      diagnostics(id, revision, rows);
    };
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, revision, anchor, caret, text, done) => {
      const request = { id, revision, anchor, caret, draft: JSON.parse(text) };
      review.admissions.push(request);
      const send = () => apply(id, revision, anchor, caret, text, accepted => {
        request.accepted = accepted;
        done(accepted);
      });
      if (review.hold) review.release = send;
      else send();
    };
  });
  const review = () => page.evaluate(() => {
    const { diagnostics, admissions } = window.winQuickFix;
    return { diagnostics, admissions };
  });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible();
  const id = await eventually(async () => (await trace()).opens.findLast(entry => entry.text === source)?.id,
    "native Clang diagnostic source");
  const frame = await pane.boundingBox();
  const index = source.indexOf("return 1") + "return 1".length;
  const fixed = source.slice(0, index) + ";" + source.slice(index);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const view = async () => (await trace()).views.findLast(entry => entry.id === id);
  const state = async () => nativeSourceState(await trace(), id, source);
  const after = async text => expect.poll(async () => (await state()).source).toBe(text);
  const close = async () => {
    await dialog.getByRole("button", { name: "Close change preview" }).click();
    await expect(dialog).toBeHidden();
  };
  const applyButton = dialog.getByRole("button", { name: "Apply to source drafts" });
  async function prepare() {
    const current = await eventually(view, "current native source viewport");
    const mark = await eventually(async () => (await review()).diagnostics
      .findLast(row => row.id === id && row.revision === current.revision)?.rows
      .find(row => /expected.*semicolon|expected.*';'/i.test(row.message)), "current clangd semicolon diagnostic");
    assert.equal(await revealNativeCaret(page, id, current.revision, mark.from), true);
    await expect.poll(async () => {
      const now = await state();
      return [now.focus, ...now.selection ?? []];
    }).toEqual([id, mark.from, mark.from]);
    key("^.");
    await expect(dialog).toBeVisible();
    await dialog.getByRole("button", { name: "Prepare provider actions" }).click();
    const fix = dialog.getByRole("button", { name: /semicolon|insert.*;/i });
    await expect(fix).toBeVisible({ timeout: 15000 });
    const action = await fix.textContent();
    await fix.click();
    await expect(applyButton).toBeVisible({ timeout: 15000 });
    await expect(dialog.locator("pre").filter({ hasText: "return 1;" })).toBeVisible();
    return { mark, action, revision: current.revision };
  }
  const prepared = await prepare();
  await applyButton.click();
  await expect(dialog.getByRole("status")).toContainText("Applied 1 source drafts");
  await after(fixed);
  await close();
  async function changeHistory(direction, expected) {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    await page.getByRole("button", { name: `${direction} workspace change`, exact: true }).click();
    await expect(dialog.getByRole("status")).toContainText(`Workspace ${direction.toLowerCase()} applied`);
    await after(expected);
    await close();
  }
  await changeHistory("Undo", source);
  await changeHistory("Redo", fixed);
  await changeHistory("Undo", source);

  const stale = await prepare();
  await page.evaluate(() => { window.winQuickFix.hold = true; });
  await applyButton.click();
  await eventually(() => page.evaluate(() => typeof window.winQuickFix.release === "function"), "held native review");
  assert.equal(await revealNativeCaret(page, id, stale.revision, stale.mark.from), true);
  key(" ");
  const newer = source.slice(0, stale.mark.from) + " " + source.slice(stale.mark.from);
  await after(newer);
  await page.evaluate(() => window.winQuickFix.release());
  await expect(dialog.getByRole("status")).toContainText("native source revision, selection or composition changed");
  await after(newer);
  const rejected = (await review()).admissions.at(-1);
  assert.equal(rejected.accepted, false);
  await close();
  const active = await view();
  assert.equal(await revealNativeCaret(page, id, active.revision, stale.mark.from + 1), true);
  key("^z");
  await after(source);
  assert.deepEqual(await pane.boundingBox(), frame);
  assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
  console.log("WinForms native Quick Fix receipt", JSON.stringify({
    prepared, stale, insertedAt: index, savedBytesPreserved: true, staleRefused: true, bounds: frame,
  }));
}

async function verifyNativeOrganizeImports(page, tree, fixture) {
  const { path, source, compiler } = fixture;
  const trace = await watchNativeSources(page);
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(pane).toBeVisible();
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(row => row.text === source);
    return opened && reading.views.findLast(row => row.id === opened.id);
  }, "native TypeScript pane");
  const { id } = mounted;
  const bounds = await pane.boundingBox(), editor = await pane.elementHandle();
  const view = async () => (await trace()).views.findLast(row => row.id === id);
  const state = async () => nativeSourceState(await trace(), id, source);
  const key = text => sendNativeKeys(text, { focusEditor: false });
  const selection = [source.indexOf(fixture.selection), source.indexOf(fixture.selection) + fixture.selection.length];
  const draft = source + "// retained dirty";
  const organized = draft.replace("import { zebra, unused, useful }", fixture.expected);
  const dialog = page.getByRole("dialog", { name: "Workspace change preview", exact: true });
  const button = name => dialog.getByRole("button", { name, exact: true });
  const status = dialog.getByRole("status");
  async function editMenu(name) {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    await page.getByRole("button", { name, exact: true }).click();
  }
  async function append(text, prior, next) {
    assert.ok(await revealNativeCaret(page, id, (await view()).revision, prior.length));
    key(text);
    await expect.poll(async () => (await state()).source).toBe(next);
    await expect.poll(async () => (await state()).selection).toEqual([next.length, next.length]);
  }
  await append("// retained dirty", source, draft);
  const revision = (await view()).revision;
  assert.ok(await revealNativeCaret(page, id, revision, selection[1], selection[0]));
  await page.evaluate(async ({ id, revision }) =>
    (await window.hickoryWinFormsSource).scrollMinimap(id, revision, 1, false), { id, revision });
  const initial = await eventually(async () => {
    const current = await view();
    return current.firstVisible === 1 && current;
  }, "scrolled native TypeScript viewport");
  assert.deepEqual([initial.anchor, initial.caret], selection);
  async function retained(expected, position = initial) {
    await expect.poll(async () => {
      const reading = await state();
      return { source: reading.source, selection: reading.selection };
    }).toEqual({ source: expected, selection: [position.anchor, position.caret] });
    const current = await view();
    for (const field of ["top", "origin", "horizontal", "column", "firstVisible", "lastVisible"]) {
      assert.equal(current[field], position[field], `retained native ${field}`);
    }
    assert.ok(await pane.evaluate((element, editor) => element === editor, editor));
    assert.deepEqual(await pane.boundingBox(), bounds);
    assert.deepEqual(await readFile(join(workspace, path)), Buffer.from(source));
  }
  async function prepare() {
    await editMenu(fixture.menu);
    await eventually(async () => {
      await button(fixture.prepare).click();
      const answer = await eventually(async () => {
        if (await button(fixture.title).isVisible()) return "ready";
        const notice = await status.textContent();
        return !notice?.startsWith("Preparing") && notice;
      }, "TypeScript action response");
      if (answer.includes("with a connected language provider")) return false;
      assert.equal(answer, "ready");
      return true;
    }, "connected TypeScript provider");
    await button(fixture.title).click();
    await expect(button("Apply to source drafts")).toBeVisible();
    await expect(dialog.getByLabel("Preview source file").locator("option:checked")).toHaveText(path);
    const visible = [draft, organized].map(text => text.split("\n").slice(0, 100).join("\n"));
    assert.deepEqual(await dialog.locator("pre").allTextContents(), visible);
  }
  const close = () => button("Close change preview").click();
  await prepare();
  await retained(draft);
  await button("Apply to source drafts").click();
  await expect(status).toContainText("Applied 1 source drafts");
  await close();
  await retained(organized);
  for (const [direction, result] of [["Undo", draft], ["Redo", organized], ["Undo", draft]]) {
    await editMenu(`${direction} workspace change`);
    await expect(status).toContainText(`Workspace ${direction.toLowerCase()} applied to 1 drafts`);
    await close();
    await retained(result);
  }

  // The old review stays open while native input advances the draft.
  // Refusal must preserve both the newer source and its viewport.
  await prepare();
  const newer = draft + "!";
  await append("!", draft, newer);
  const newerView = await view();
  const editCount = (await trace()).edits.length;
  await button("Apply to source drafts").click();
  await expect(status).toContainText("changed. Prepare the proposal again");
  await close();
  await retained(newer, newerView);
  assert.equal((await trace()).edits.length, editCount);
  const candidate = join(workspace, "reviewed.ts");
  await writeFile(candidate, organized);
  execFileSync(process.execPath, [compiler, "--noEmit", "--strict", "--target", "ES2022", "--module", "ESNext",
    "--moduleResolution", "bundler", "--ignoreConfig", candidate], { timeout: 30000 });
  assert.ok(await revealNativeCaret(page, id, (await view()).revision, newer.length, source.length));
  key("{BACKSPACE}");
  await expect.poll(async () => (await state()).source).toBe(source);
  assert.deepEqual(await readFile(join(workspace, path)), Buffer.from(source));
  console.log("WinForms native Organize imports receipt", JSON.stringify({
    selection, top: initial.top, firstVisible: initial.firstVisible, bounds, savedBytesPreserved: true,
    staleRefused: true, strictTypeScript: true,
  }));
}

async function verifyNativeNavigation(page, tree, { origin, target }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const activeTab = file => page.getByRole("tab").filter({ hasText: file.path });
  const readView = async file => {
    const reading = await trace();
    const opened = reading.opens.findLast(entry => entry.text === file.source);
    return opened && reading.views.findLast(view => view.id === opened.id && view.id === reading.focus);
  };
  const expectCaret = async (file, offset) => {
    await expect(activeTab(file)).toHaveAttribute("aria-selected", "true");
    return eventually(async () => {
      const view = await readView(file);
      if (view?.anchor === offset && view.caret === offset) return view;
    }, file.path + " focused caret at " + offset, 15000);
  };
  const request = async (keys, query, accept) => eventually(async () => {
    const before = (await trace()).carets.length;
    key(keys);
    const caret = await eventually(async () => (await trace()).carets.slice(before)
      .find(row => row.reason === "navigation:" + query), query + " native request", 5000);
    const packet = await eventually(async () => (await trace()).packets.findLast(row =>
      row.id === caret.id && row.sequence === caret.sequence && row.data.navigation &&
      row.data.hint?.label !== "Searching…"), query + " native reply", 15000);
    if (accept(packet.data.rows)) return packet;
    // A provider can finish indexing imports after the first native query.
    key("{ESC}");
    await delay(250);
  }, query + " indexed locations", 35000);
  const bound = await pane.boundingBox();
  await tree.getByTitle(origin.path, { exact: true }).click();
  await expect(activeTab(origin)).toHaveAttribute("aria-selected", "true");
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(entry => entry.text === origin.source);
    return opened && reading.views.findLast(view => view.id === opened.id);
  }, "native navigation origin");
  const use = origin.source.lastIndexOf("value");
  const declaration = target.source.indexOf("value");
  assert.equal(await revealNativeCaret(page, mounted.id, mounted.revision, use + 2), true);
  const before = await expectCaret(origin, use + 2);
  assert.ok(before.firstVisible > 0, "The original viewport must start below the first row.");
  const isTarget = row => row.label === target.path && row.detail === "1:13";
  const definition = await request("{F12}", "definition", rows => rows.length === 1 && isTarget(rows[0]));
  assert.deepEqual(await pane.boundingBox(), bound);
  key("{ENTER}");
  await expectCaret(target, declaration);
  key("^%{LEFT}");
  const back = await expectCaret(origin, use + 2);
  assert.equal(back.firstVisible, before.firstVisible);
  assert.equal(back.horizontal, before.horizontal);
  key("^%{RIGHT}");
  await expectCaret(target, declaration);
  const address = `${origin.source.slice(0, use).split("\n").length}:7`;
  const isUsage = row => row.label === origin.path && row.detail === address;
  const references = await request("+{F12}", "references", rows =>
    rows.some(isUsage) && rows.some(isTarget));
  const index = references.data.rows.findIndex(isUsage);
  if (index > 0) {
    key(`{DOWN ${index}}`);
    await expect.poll(async () => (await trace()).selections.findLast(row =>
      row.id === references.id && row.sequence === references.sequence)?.index).toBe(index);
  }
  key("{ENTER}");
  await expectCaret(origin, use);
  assert.deepEqual(await pane.boundingBox(), bound);
  assert.deepEqual((await trace()).edits, []);
  for (const file of [origin, target]) {
    assert.ok((await readFile(join(workspace, file.path))).equals(Buffer.from(file.source)));
  }
  console.log("WinForms native navigation receipt", JSON.stringify({
    origin: { path: origin.path, caret: use + 2, firstVisible: before.firstVisible, horizontal: before.horizontal },
    returned: { caret: back.caret, firstVisible: back.firstVisible, horizontal: back.horizontal },
    definition: definition.data.rows, references: references.data.rows, finalCaret: use, bounds: bound,
  }));
}

async function fenceCompletionFixtures() {
  await configurePythonProvider();
  const cases = {};
  for (const kind of ["ordinary", "runnable"]) {
    const path = kind + ".md";
    const info = kind === "runnable" ? 'python exec="true" id="book"' : "python";
    const label = "priceCents";
    const source = [
      "# Notebook 🐝", "", "  ```" + info,
      "  class Book:", "      priceCents: int = 799",
      "      def checkout(self, amount: int, currency: str) -> str:",
      "          return currency", "  book = Book()", "  book.priceCents",
      "  ```", "", "```python", "neighbor = 1", "```", "",
    ].join("\r\n");
    const anchor = source.lastIndexOf(label);
    const preceding = source.slice(0, anchor).split("\n");
    cases[kind] = { path, source, anchor, label, trigger: ".", prefix: "pC",
      line: preceding.length - 1, character: preceding.at(-1).length };
    await writeFile(join(workspace, path), source);
  }
  return cases;
}

// This is the same mounted control used by the controlled contributor
// replay. The accessibility label reads the displayed active parameter.
function nativeParameter() {
  return execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
    $window = Get-Process -Id ${app.pid}
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($window.MainWindowHandle)
    $any = [System.Windows.Automation.Condition]::TrueCondition
    foreach ($element in $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $any)) {
      if (!$element.Current.IsOffscreen -and $element.Current.Name -match '^Call signature[.] .+[.] Active parameter (.+)$') {
        $Matches[1]
        break
      }
    }
  `], { encoding: "utf8", timeout: 10000, windowsHide: true }).trim();
}

async function verifyNativeRoutedCompletion(page, tree, cases, { fences = false } = {}) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const replies = [];
  if (fences) page.on("websocket", socket => {
    const pending = new Map();
    const frame = data => Buffer.isBuffer(data) && data[0] === 2
      ? JSON.parse(data.subarray(1).toString()) : undefined;
    socket.on("framesent", ({payload}) => {
      const request = frame(payload);
      if (request?.method === "hick/completion" || request?.method === "textDocument/completion") {
        pending.set(request.id, request.params);
      }
    });
    socket.on("framereceived", ({payload}) => {
      const reply = frame(payload);
      const params = pending.get(reply?.id);
      if (!params) return;
      pending.delete(reply.id);
      const items = reply.result?.items ?? reply.result;
      const labels = Array.isArray(items) ? items.map(item => item.label) : [];
      replies.push({ uri: params.textDocument.uri, position: params.position, context: params.context, labels });
    });
  });
  if (fences) await page.reload();
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  // SendKeys treats these punctuation marks as control syntax. Escape only
  // typed source text, so the explicit completion shortcut remains a chord.
  const type = source => key(source.replace(/[+^%~(){}\[\]]/g, mark => "{" + mark + "}"));
  for (const [language, profile] of Object.entries(cases)) {
    const { path, source, anchor, label, trigger, prefix } = profile;
    console.log("WinForms completion route", language, path);
    await tree.getByTitle(path, { exact: true }).click();
    await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
    await expect(pane).toBeVisible();
    const native = await eventually(async () => {
      const reading = await trace();
      const opened = reading.opens.findLast(entry => entry.text === source);
      return opened && reading.views.findLast(view => view.id === opened.id);
    }, language + " native viewport");
    const { id, revision } = native;
    const end = anchor + label.length;
    const start = anchor - trigger.length;
    const left = source.slice(0, start);
    const right = source.slice(end);
    const typed = left + trigger + prefix + right;
    const typedCaret = anchor + prefix.length;
    const expectState = (draft, caret) => expect.poll(async () => nativeSourceState(await trace(), id, source))
      .toEqual({ source: draft, selection: [caret, caret], focus: id });
    const uri = "hick:///" + encodeURIComponent(path);
    const fencedReply = (column, typedTrigger) => replies.find(reply => reply.uri === uri &&
      reply.position.line === profile.line && reply.position.character === column &&
      (!typedTrigger || reply.context?.triggerCharacter === trigger) && reply.labels.includes(label));
    if (!fences) await eventually(async () => (await contributorProviderEvents()).some(event =>
      event.route_open === language && event.languageId === language), language + " provider open");
    assert.equal(await revealNativeCaret(page, id, revision, end), true, language + " caret reveal");
    await expectState(source, end);
    const bounds = await pane.boundingBox();
    if (fences) {
      await eventually(async () => {
        key("^ ");
        await delay(150);
        return fencedReply(profile.character + label.length);
      }, language + " mounted provider warmup", 20000);
      key("{ESC}");
    }
    key(`{BACKSPACE ${end - start}}`);
    await expectState(left + right, start);
    if (trigger) {
      type(trigger);
      await expectState(left + trigger + right, anchor);
      await eventually(async () => fences ? fencedReply(profile.character, true) :
        (await contributorProviderEvents()).some(event => event.route_completion === language && event.prefix === "" &&
          event.context?.triggerCharacter === trigger.at(-1)), language + " punctuation request", 15000);
    }
    type(prefix);
    await expectState(typed, typedCaret);
    if (!trigger) key("^ ");
    const prefixOffer = await eventually(async () => {
      const reading = await trace();
      const caret = reading.carets.findLast(row => row.id === id && row.caret === typedCaret);
      const packet = reading.packets.findLast(row => row.id === id && row.sequence === caret?.sequence && row.data.rows);
      return packet?.data.rows.some(row => row.label === label) && packet;
    }, language + " native prefix offer", 15000);
    if (!fences) assert.deepEqual(prefixOffer.data.rows.map(row => row.label), [label]);
    const completion = fences ? fencedReply(profile.character + prefix.length) :
      (await contributorProviderEvents()).find(event => event.route_completion === language &&
        event.prefix === prefix && event.position.line === profile.line &&
        event.position.character === profile.character + prefix.length);
    assert.ok(completion, language + " exact provider prefix and position");
    const index = prefixOffer.data.rows.findIndex(row => row.label === label);
    if (index > 0) {
      key(`{DOWN ${index}}`);
      await expect.poll(async () => (await trace()).selections.findLast(row =>
        row.id === id && row.sequence === prefixOffer.sequence)?.index).toBe(index);
    }
    key(trigger ? "{TAB}" : "{ENTER}");
    await expectState(source, end);
    key("^z");
    await expectState(typed, typedCaret);
    key("^+z");
    await expectState(source, end);
    const signatures = [];
    if (fences) {
      key(`{BACKSPACE ${label.length}}checkout{(}`);
      const opening = "checkout(";
      const before = source.slice(0, anchor);
      const closer = await eventually(async () => {
        const reading = nativeSourceState(await trace(), id, source);
        if (reading.source === before + opening + right) return { text: "" };
        if (reading.source === before + opening + ")" + right) return { text: ")" };
      }, language + " native call opener");
      for (const [entered, active] of [[opening, "amount: int"], [opening + "1, ", "currency: str"]]) {
        if (entered !== opening) type("1, ");
        const caret = anchor + entered.length;
        await expectState(before + entered + closer.text + right, caret);
        await expect.poll(nativeParameter).toBe(active);
        signatures.push({ caret, active });
      }
      key(`${closer.text ? "{DELETE}" : ""}{BACKSPACE ${opening.length + 3}}${label}`);
      await expectState(source, end);
    }
    const last = (await trace()).views.findLast(view => view.id === id);
    assert.equal(last.firstVisible, native.firstVisible);
    assert.equal(last.horizontal, native.horizontal);
    assert.deepEqual(await pane.boundingBox(), bounds);
    assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
    console.log("WinForms routed completion receipt", JSON.stringify({
      language, path, trigger, prefix, typed, accepted: source, selection: [end, end], bounds, signatures,
    }));
  }
  if (fences) assert.ok(!(await readdir(workspace)).some(path => path.endsWith(".py")));
  console.log("WinForms routed completion count", Object.keys(cases).length);
}

async function verifyNativeContributor(page, tree, profile, requests) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const replyIds = new Set();
  const documentationReplies = new Set();
  const diagnostics = new Set();
  let holdSignature = false;
  let heldSignatureId;
  let retiredSignatureReply = false;
  page.on("websocket", socket => {
    const completionRequests = new Set();
    function lsp(payload) {
      return Buffer.isBuffer(payload) && payload[0] === 2
        ? JSON.parse(payload.subarray(1).toString()) : null;
    }
    socket.on("framesent", ({ payload }) => {
      const request = lsp(payload);
      const completion = request?.method === "hick/completion" || request?.method === "textDocument/completion";
      if (completion || request?.method?.startsWith("textDocument/")) {
        const { textDocument, position, context } = request.params ?? {};
        requests.push({ method: request.method, uri: textDocument?.uri, position, context });
      }
      if (completion) completionRequests.add(request.id);
      if (request?.method === "completionItem/resolve" && request.params.label === profile.heldDocumentation) {
        replyIds.add(request.id);
      }
      if (holdSignature && heldSignatureId === undefined && request?.method === "textDocument/signatureHelp" &&
          request.params.position.line === profile.line && request.params.position.character === profile.character + "checkout(".length) {
        heldSignatureId = request.id;
      }
    });
    socket.on("framereceived", ({ payload }) => {
      const reply = lsp(payload);
      if (reply?.method === "textDocument/publishDiagnostics") {
        diagnostics.add(reply.params.uri);
        requests.push({ publication: reply.params.uri });
      }
      if (completionRequests.delete(reply?.id)) {
        const items = reply.result?.items ?? reply.result;
        requests.push({ completion: Array.isArray(items) ? items.map(item => item.label) : null,
          error: reply.error?.message });
      }
      if (replyIds.has(reply?.id) && reply.result?.documentation) documentationReplies.add(reply.id);
      if (heldSignatureId !== undefined && reply?.id === heldSignatureId && reply.result === null) {
        retiredSignatureReply = true;
      }
    });
  });
  const hold = nativeContributorOccurrences ? await holdOuterOccurrenceReply(page, profile.path) : null;
  const beforeReload = (await contributorProviderEvents()).length;
  await page.reload();
  await expect(pane).toBeVisible({ timeout: 25000 });
  if (!hold) {
    await eventually(async () => (await contributorProviderEvents()).slice(beforeReload).some(event =>
      event.route_open === "python" && event.uri.endsWith("/" + profile.projectedPath)),
      "the project's projected Python document to open");
  }
  const trace = await watchNativeSources(page, profile.source);
  await tree.getByTitle(profile.path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: profile.path })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible();
  const bounds = await pane.boundingBox();
  const nativeView = await eventually(async () => {
    const reading = await trace();
    return reading.views.findLast(view => view.id === reading.contributor);
  }, "native contributor viewport");
  const { id, revision } = nativeView;
  if (hold) {
    await verifyContributorOccurrences(page, pane, trace, profile, id, revision, hold);
    return;
  }
  const authoredUri = "hick:///" + encodeURIComponent(profile.path);
  await eventually(() => diagnostics.has(authoredUri), "diagnostics addressed to the opened contributor");
  const end = profile.anchor + profile.label.length;
  assert.equal(await revealNativeCaret(page, id, revision, end), true, "The native contributor could not reveal the target member.");
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const state = async () => nativeSourceState(await trace(), id, profile.source);
  const expectState = (source, caret) => expect.poll(state).toEqual({ source, selection: [caret, caret], focus: id });
  const from = profile.anchor - profile.trigger.length;
  const suffix = profile.source.slice(end);
  const offer = async () => (await trace()).packets.findLast(packet => packet.id === id && Array.isArray(packet.data.rows));
  const labels = [...profile.alternateLabels, profile.label];

  await expectState(profile.source, end);
  key(`{BACKSPACE ${end - from}}`);
  await expectState(profile.source.slice(0, from) + suffix, from);
  key(profile.trigger);
  await expectState(profile.source.slice(0, profile.anchor) + suffix, profile.anchor);
  await eventually(async () => (await trace()).carets.some(row => row.id === id && row.caret === profile.anchor &&
    row.reason === "typed" && row.typed === profile.trigger), "the native punctuation typing event");
  await expect.poll(async () => (await offer())?.data.rows?.map(row => row.label), { timeout: 15000 }).toEqual(labels);
  const triggerOffer = await offer();
  key(profile.prefix);
  const typed = profile.source.slice(0, profile.anchor) + profile.prefix + suffix;
  const typedCaret = profile.anchor + profile.prefix.length;
  await expectState(typed, typedCaret);
  await expect.poll(async () => {
    const current = await offer();
    return current?.sequence > triggerOffer.sequence ? current.data.rows?.map(row => row.label) : null;
  }, { timeout: 15000 }).toEqual(labels);
  const prefixOffer = await offer();
  key("{DOWN}");
  await expect.poll(async () => (await trace()).selections.findLast(row => row.id === id)?.index).toBe(1);
  assert.equal((await trace()).selections.at(-1).sequence, prefixOffer.sequence);
  await expectState(typed, typedCaret);
  await eventually(() => stat(join(temp, "routed-release.held")).then(() => true, () => false), "held provider documentation");
  key("{DOWN 3}");
  await expect.poll(async () => (await trace()).selections.findLast(row => row.id === id)?.index).toBe(labels.length - 1);
  const documentation = profile.deferredDocumentation[profile.label];
  await expect.poll(async () => (await offer())?.data.rows?.at(-1)?.info).toContain(documentation);
  const selected = await offer();
  await writeFile(join(temp, "routed-release"), "");
  await expect.poll(() => documentationReplies.size).toBeGreaterThan(0);
  await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
  assert.deepEqual(await offer(), selected);
  await expectState(typed, typedCaret);
  key("{TAB}");
  await expectState(profile.source, end);
  key("^z");
  await expectState(typed, typedCaret);
  key("^+z");
  await expectState(profile.source, end);
  const signatures = [];
  if (profile.callParameters) {
    const opening = "checkout(";
    const call = profile.callParameters;
    const prefix = profile.source.slice(0, profile.anchor);
    key(`{BACKSPACE ${profile.label.length}}checkout{(}`);
    const closer = await eventually(async () => {
      const observed = await state();
      const caret = profile.anchor + opening.length;
      if (observed.focus !== id || !observed.selection || observed.selection.some(offset => offset !== caret)) return;
      const exact = prefix + opening;
      if (observed.source === exact + suffix) return { text: "" };
      if (observed.source === exact + ")" + suffix) return { text: ")" };
    }, "native call opener");
    async function readArgument(entered, active) {
      const source = prefix + entered + closer.text + suffix;
      const caret = profile.anchor + entered.length;
      await expectState(source, caret);
      await expect.poll(async () => {
        const packet = await offer();
        const hint = packet?.data.hint;
        return hint?.active ? hint.label.slice(...hint.active) : null;
      }).toBe(active);
      return { source, caret, active };
    }
    signatures.push(await readArgument(opening, call.first));
    await expect.poll(nativeParameter).toBe(call.first);
    key(call.typed);
    const second = opening + call.typed;
    signatures.push(await readArgument(second, call.second));
    await expect.poll(nativeParameter).toBe(call.second);
    holdSignature = true;
    await writeFile(join(temp, "routed-release.signature-armed"), "");
    key(`{LEFT ${call.typed.length}}`);
    await eventually(() => stat(join(temp, "routed-release.signature-held")).then(() => true, () => false),
      "held first-argument reply");
    key(`{RIGHT ${call.typed.length}}2`);
    const changed = second + "2";
    await readArgument(changed, call.second);
    await writeFile(join(temp, "routed-release.signature"), "");
    await expect.poll(() => retiredSignatureReply).toBe(true);
    signatures.push(await readArgument(changed, call.second));
    await expect.poll(nativeParameter).toBe(call.second);
    // Restore the fixture through the mounted editor so the ordinary
    // Close Window action can succeed without a dirty-draft confirmation.
    key(`${closer.text ? "{DELETE}" : ""}{BACKSPACE ${changed.length}}${profile.label}`);
    await expectState(profile.source, end);
  }
  assert.deepEqual(await pane.boundingBox(), bounds);
  const provider = contributorFixture("verify");
  console.log("WinForms contributor completion receipt", JSON.stringify({
    path: profile.path, typed, accepted: profile.source, selections: { typed: typedCaret, accepted: end },
    bounds, documentation, provider, signatures,
  }));
}

async function contributorProviderEvents() {
  const contents = await readFile(join(temp, "routes.jsonl"), "utf8").catch(() => "");
  return contents.split("\n").slice(0, -1).filter(Boolean).map(line => JSON.parse(line));
}
</ui:copy>

<ui:copy id="windows-window-replay">
try {
  const debuggerOrigin = `http://127.0.0.1:${debug}`;
  try {
    await eventually(() => {
      if (app.exitCode !== null) throw new Error("The app exited before WebView2 opened.");
      return fetch(`${debuggerOrigin}/json/version`, { signal: AbortSignal.timeout(1000) })
        .then(response => response.ok).catch(() => false);
    }, "WebView2", 75000);
  } catch (error) {
    const log = await readFile(join(temp, "engine", "engine", "engine.log"), "utf8").catch(() => "");
    const details = log.trim().split(/\r?\n/).slice(-10).join("\n");
    throw new Error([error.message, workspaceWindowStatus(), details].filter(Boolean).join("\n"), { cause: error });
  }
  browser = await chromium.connectOverCDP(debuggerOrigin, { noDefaults: true });
  const page = await eventually(() => browser.contexts().flatMap(context => context.pages())
    .find(tab => new URL(tab.url()).pathname === "/simple.html"), "the WinForms workspace");
  const tree = page.locator('[aria-label="Files"]');
  const endpoint = new URL("/api/files", page.url());
  const refused = await fetch(endpoint, { headers: { Origin: "https://other.example" } });
  assert.equal(refused.status, 403);

  if (routed) {
    await verifyNativeRoutedCompletion(page, tree, routed, { fences: nativeFences });
  } else if (navigation) {
    await verifyNativeNavigation(page, tree, navigation);
  } else if (quickFix) {
    await verifyNativeQuickFix(page, tree, quickFix);
  } else if (imports) {
    await verifyNativeOrganizeImports(page, tree, imports);
  } else if (rename) {
    await verifyNativeRename(page, tree, rename);
  } else if (lines) {
    await verifyNativeLines(page, tree, lines);
  } else if (inline) {
    const reports = [];
    try {
      await verifyNativeInlineReading(page, tree, inline, reports);
    } catch (error) {
      const packets = await page.evaluate(() => Object.fromEntries(
        Object.entries(window.winInline ?? {}).map(([kind, rows]) => [kind, rows.slice(-3)]))).catch(() => undefined);
      console.error("WinForms inline reading trace", JSON.stringify({ packets, reports: reports.slice(-4) }).slice(0, 8000));
      throw error;
    }
  } else if (contributor) {
    const requests = [];
    try {
      await verifyNativeContributor(page, tree, contributor, requests);
    } catch (error) {
      const native = await page.evaluate(() => {
        const trace = window.winContributor;
        return trace && { carets: trace.carets.slice(-8), selections: trace.selections.slice(-8),
          labels: trace.packets.slice(-8).map(packet => packet.data.rows?.map(row => row.label)) };
      }).catch(() => undefined);
      console.error("WinForms contributor diagnostics", JSON.stringify({
        native, browser: requests.slice(-12), provider: (await contributorProviderEvents()).slice(-12),
      }));
      throw error;
    }
  } else if (nativeEditor) {
    if (!nativeGrouped) await verifyNativeEditor(page, tree);
    const keys = { undo: "^z", redo: "^+z", escape: "{ESC}" };
    const grouped = await verifyDesktopGroupedEditing({
      page, source: groupedPath, bridgeName: "hickoryWinFormsSource",
      focus: () => sendNativeKeys("{HOME}"),
      key: action => sendNativeKeys(keys[action] ?? action),
    });
    console.log("WinForms grouped-editing receipt", JSON.stringify(grouped));
    if (nativeRoom) await verifyNativeRoom(page, tree, endpoint);
  } else {
    const editor = page.locator(".cm-content").and(page.locator(`[aria-label=${JSON.stringify(name)}]`));
    await expect(editor).toHaveText("first line");
    await expect(editor).toHaveAttribute("contenteditable", "true");
    await expect(tree.locator('[title="sibling.txt"]')).toBeVisible();
    await editor.press("End");
    await page.keyboard.insertText(" from WinForms");
    assert.equal(await readFile(source, "utf8"), "first line\n");
    await page.locator("nav").getByText("File", { exact: true }).click();
    await page.getByRole("button", { name: "Save", exact: true }).click();
    await eventually(async () => await readFile(source, "utf8") === "first line from WinForms\n", "the guarded save");

    await tree.locator('[title="generated.txt"]').click();
    await expect(page.locator('.cm-content[aria-label="generated.txt"]')).toHaveAttribute("contenteditable", "false");
    assert.equal(await readFile(join(workspace, "generated.txt"), "utf8"), "Generated source\n");
  }

  if (contributor || routed || navigation || quickFix || imports || rename || lines || inline) {
    await expect.poll(() => page.evaluate(() =>
      window.dispatchEvent(new Event("beforeunload", { cancelable: true }))),
    { message: "The editor replay should leave a clean workspace." }).toBe(true);
  }
  execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-Command",
    `if (-not (Get-Process -Id ${app.pid}).CloseMainWindow()) { exit 1 }`],
    { windowsHide: true, timeout: 10000 });
  const exit = await Promise.race([stopped, delay(25000, null, { ref: false })]);
  assert.equal(exit?.[0], 0, "Closing the last window should stop the app. " +
    (exit ? "" : workspaceWindowStatus()));
  await eventually(() => fetch(endpoint, { signal: AbortSignal.timeout(1000) })
    .then(() => false).catch(() => true), "the workspace host to detach", 10000);
  if (!focusedNative) {
    console.log(nativeEditor ? `Native WinForms saved an exact edit in ${fixture.length} bytes.` : "WinForms workspace smoke passed.");
  }
  if (nativeRoom) console.log("Native WinForms and Yjs converged, and native Undo preserved the peer edit.");
} finally {
  try {
    if (browser) await browser.close();
  } finally {
    if (app.pid && app.exitCode === null) {
      try { execFileSync("taskkill.exe", ["/PID", String(app.pid), "/T", "/F"], { stdio: "ignore" }); }
      catch { if (app.exitCode === null) app.kill(); }
      await Promise.race([stopped, delay(5000, undefined, { ref: false })]);
    }
    await rm(temp, { recursive: true, force: true, maxRetries: 4 });
  }
}
</ui:copy>

<ui:file path="scripts/test-simple-windows.mjs"><ui:paste select="#windows-window-smoke"/><ui:paste select="#windows-contributor-completion"/><ui:paste select="#windows-window-replay"/></ui:file>

</ui:doc>
