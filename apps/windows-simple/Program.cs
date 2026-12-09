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

internal sealed record WorkspaceLaunch(string Root, string? File, ushort Port, Uri? Server = null, string? InitialAction = null)
{
    public static WorkspaceLaunch? Parse(string[] args)
    {
        string? root = null;
        string? file = null;
        ushort port = 38174;
        var hasPort = false;
        string? initialAction = null;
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
            initialAction = choice.InitialAction;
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
        return new WorkspaceLaunch(root, file, port, InitialAction: initialAction);
    }

    private static (string? Folder, Uri? Server, string? InitialAction) ShowWelcome(bool allowServer)
    {
        var folder = new TaskDialogButton("Open Directory…");
        var server = new TaskDialogButton("Connect to a Workspace Server…");
        var newTab = new TaskDialogButton("New Tab");
        var newProject = new TaskDialogButton("New Project…");
        var newWindow = new TaskDialogButton("New Window");
        var page = new TaskDialogPage
        {
            Caption = "Hickory Docs",
            Heading = "Welcome to Hickory Docs",
            DefaultButton = folder,
        };
        page.Buttons.Add(folder);
        if (allowServer)
        {
            page.Buttons.Add(server);
            page.Buttons.Add(newTab);
            page.Buttons.Add(newProject);
            page.Buttons.Add(newWindow);
        }
        page.Buttons.Add(TaskDialogButton.Cancel);

        while (true)
        {
            var choice = TaskDialog.ShowDialog(page);
            if (choice == folder || choice == newTab || choice == newProject)
            {
                var action = choice == newTab ? "file.new" : choice == newProject ? "file.newProject" : null;
                var description = choice == newProject ? "Choose the parent folder" : "Open Directory";
                var path = PickFolder(description: description);
                if (path is not null) return (path, null, action);
            }
            else if (choice == server)
            {
                var address = PromptForServer();
                if (address is not null) return (null, address, null);
            }
            else if (choice == newWindow)
            {
                var start = new System.Diagnostics.ProcessStartInfo(Application.ExecutablePath);
                start.ArgumentList.Add("--blank-window");
                using var launched = System.Diagnostics.Process.Start(start);
            }
            else return (null, null, null);
        }
    }

    internal static string? PickFolder(IWin32Window? owner = null, string description = "Open Directory")
    {
        using var picker = new FolderBrowserDialog { Description = description, UseDescriptionForTitle = true };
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
        Query = File is not null ? $"path={Uri.EscapeDataString(File)}"
            : InitialAction is not null ? $"new={Uri.EscapeDataString(InitialAction)}" : ""
    }.Uri;
}
