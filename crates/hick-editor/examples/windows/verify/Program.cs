using System.Diagnostics;
using System.Drawing.Imaging;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Hickory.Editor;

internal static class Verify
{
    private record State(string Text, int Selection, int SelectedUnits,
                          int SelectionX, int SelectionY, int? PointerOffset = null, bool? IBeam = null);

    [STAThread]
    private static int Main(string[] args)
    {
        try
        {
            if (args is ["--measure", var fixture, var workload, var backend, var output])
            {
                ApplicationConfiguration.Initialize();
                MeasureWorkload(fixture, workload, backend, output);
                return 0;
            }
            if (args is ["--room-preview", var endpoint])
            {
                ApplicationConfiguration.Initialize();
                SavedRoomPreview(new Uri(endpoint));
                return 0;
            }
            if (args is ["--room-reconnect", var room, var roomCapture])
            {
                PrepareCapture(roomCapture);
                ApplicationConfiguration.Initialize();
                LiveRoomReconnect(new Uri(room), roomCapture);
                return 0;
            }
            if (args.SequenceEqual(["--replicas-only"]))
            {
                ApplicationConfiguration.Initialize();
                ReplicaHistory(SoftWrap.Off);
                ReplicaHistory(SoftWrap.Prose);
                return 0;
            }
#if HICK_EDITOR_WEBVIEW2
            if (args.SequenceEqual(["--katex-only"]))
            {
                ApplicationConfiguration.Initialize();
                KaTexPreview();
                return 0;
            }
#endif
            if (args is ["--opening-markdown-only", var markdownFixture])
            {
                ApplicationConfiguration.Initialize();
                OpeningMarkdownReplay(markdownFixture);
                return 0;
            }
            if (args.SequenceEqual(["--markdown-only"]))
            {
                ApplicationConfiguration.Initialize();
                MarkdownPreviews();
                InlineMarkdownPreviews();
                WrappedInlineMarkdownPreviews();
                return 0;
            }
            if (args is ["--wrap-only", var readme])
            {
                ApplicationConfiguration.Initialize();
                BalancedWrapping(readme);
                return 0;
            }
            if (args is ["--code-context-only"])
            {
                ApplicationConfiguration.Initialize();
                ContextualCodeWrapping();
                return 0;
            }
            if (args is ["--source-multiple-selections-only"])
            {
                ApplicationConfiguration.Initialize();
                SourceMultipleSelections();
                return 0;
            }
            if (args is ["--find-only", var findFixture])
            {
                ApplicationConfiguration.Initialize();
                FindReplay(findFixture);
                return 0;
            }
            if (args is ["--large-paste-only"])
            {
                ApplicationConfiguration.Initialize();
                LargePaste();
                return 0;
            }
            if (args is ["--composition-only"])
            {
                ApplicationConfiguration.Initialize();
                CompositionReplay();
                return 0;
            }
            if (args is ["--workspace-source-only"])
            {
                ApplicationConfiguration.Initialize();
                WorkspaceSource();
                return 0;
            }
            if (args is ["--native-parity-only", var capture])
            {
                PrepareCapture(capture);
                ApplicationConfiguration.Initialize();
                Replay(capture);
                return 0;
            }
            if (args.Length != 2)
                throw new ArgumentException("Usage: Verify BLAZOR_README NEW_OUTPUT_DIRECTORY");
            PrepareCapture(args[1]);
            ApplicationConfiguration.Initialize();
            Replay(args[1]);
            CheckWindowsLineEndings();
            WholeDocumentSelection();
            OversizedLine(args[1]);
            LargeFile(args[0], args[1]);
            return 0;
        }
        catch (Exception exception)
        {
            Console.Error.WriteLine(exception);
            return 1;
        }
    }

    private static void PrepareCapture(string path)
    {
        if (Directory.Exists(path))
            throw new ArgumentException("Use a fresh capture directory.");
        Directory.CreateDirectory(path);
    }

    private static void SourceMultipleSelections()
    {
        const string source = "# 🐝\r\ncall(alpha, alpha)\r\n";
        var first = (long)source.IndexOf("alpha", StringComparison.Ordinal);
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var input = Input(editor);
        using var form = Mount(editor, input);
        var edits = new List<HickoryEditor.WorkspaceEdit>();
        editor.WorkspaceSourceEdited += edits.Add;
        editor.OpenFind();
        var panel = editor.Controls["source-find-panel"]!;
        ((TextBox)panel.Controls["source-find-query"]!).Text = "alpha";
        ((Button)panel.Controls["source-find-select-matches"]!).PerformClick();
        Require(Until(() => !panel.Visible && input.Focused && editor.SourceSelection == (first, 5L)),
            "Find did not activate the first of two source selections.");
        SendKeys.SendWait("x");
        Require(Until(() => edits.Count == 1) && edits[0].Batch?.Count == 2 &&
            editor.ReadSourceLine(1) == "call(x, x)\r\n" && editor.SourceSelection == (first + 1, 0L),
            "Typing did not deliver one two-range source batch.");
        input.Undo();
        Require(editor.ReadSourceLine(1) == "call(alpha, alpha)\r\n" && editor.SourceSelection == (first, 5L),
            "Undo did not restore exact source and its primary selection.");
        input.Redo();
        Clipboard.SetText("🧪", TextDataFormat.UnicodeText);
        input.Paste();
        Require(editor.ReadSourceLine(1) == "call(x🧪, x🧪)\r\n",
            "Redo did not restore both paste destinations.");
        SendKeys.SendWait("{BACKSPACE}");
        Require(editor.ReadSourceLine(1) == "call(x, x)\r\n", "Backspace did not remove two complete graphemes.");
        input.Undo();
        SendKeys.SendWait("{ESC}");
        SendKeys.SendWait("z");
        Require(editor.ReadSourceLine(1) == "call(x🧪z, x🧪)\r\n", "Escape left the second caret active.");
        Require(editor.RevealWorkspaceSelection(editor.WorkspaceRevision, first, first + 1, null) &&
            !editor.SelectSourceRectangle(), "A single-row selection was accepted as a rectangle.");
        Require(editor.RevealWorkspaceSelection(editor.WorkspaceRevision, 0, first + 1, null) &&
            editor.SelectSourceRectangle() && editor.SourceSelection == (6L, first - 5),
            "RichEdit did not accept the cross-row column selection.");
        Require(editor.RevealSourceOffset(2) && editor.AddSourceCursor(1), "RichEdit could not add a caret below.");
        SendKeys.SendWait("Q");
        Require(editor.ReadSourceLine(0) == "# Q🐝\r\n" &&
            editor.ReadSourceLine(1)?.StartsWith("caQll(", StringComparison.Ordinal) == true,
            "RichEdit did not type at the two row-aligned carets.");
        Console.WriteLine("Verified WinForms Find selections, grouped RichEdit input, column and adjacent carets, and exact history.");

        static bool Until(Func<bool> ready)
        {
            var timer = Stopwatch.StartNew();
            while (!ready() && timer.ElapsedMilliseconds < 5000)
            {
                Application.DoEvents();
                Thread.Sleep(10);
            }
            return ready();
        }
    }

    private static void FindReplay(string readme)
    {
        const string marker = "🐝Marker";
        var document = new string('x', 65_534) + marker + "\r\n"
            + string.Concat(Enumerable.Repeat(File.ReadAllText(readme), 128)) + "🐝marker\r\n";
        using var window = new Form { ClientSize = new Size(680, 280) };
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(document)) { Dock = DockStyle.Fill };
        window.Controls.Add(editor);
        window.Show();
        window.Activate();
        var text = editor.Controls.OfType<RichTextBox>().Single();
        text.Focus();
        Application.DoEvents();
        var bounds = text.Bounds;
        SendKeys.SendWait("^f");
        Application.DoEvents();
        var panel = editor.Controls["source-find-panel"] ?? throw new InvalidOperationException("Find panel is missing.");
        var query = (TextBox)panel.Controls["source-find-query"]!;
        var replacement = (TextBox)panel.Controls["source-find-replacement"]!;
        var replace = panel.Controls.OfType<Button>().Single(button => button.Text == "Replace");
        Require(panel.Visible && query.Focused && text.Bounds == bounds, "Find disturbed the mounted editor.");
        query.Text = marker;
        var tail = document.Length - marker.Length - 2;

        void WaitUntil(Func<bool> condition, string failure)
        {
            var deadline = Stopwatch.StartNew();
            while (!condition() && deadline.ElapsedMilliseconds < 5000)
            {
                Application.DoEvents();
                Thread.Sleep(10);
            }
            Require(condition(), failure);
        }

        SendKeys.SendWait("{ENTER}");
        WaitUntil(() => editor.SourceSelection == (65_534, marker.Length), "Find missed the window boundary.");
        SendKeys.SendWait("{F3}");
        WaitUntil(() => editor.SourceSelection == (tail, marker.Length), "Find Next missed the distant match.");
        editor.ReadOnly = true;
        Require(!replace.Enabled, "Read-only source allows replacement.");
        editor.ReadOnly = false;
        replacement.Text = "é replaced";
        replace.PerformClick();
        Require(editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("é replaced\r\n", StringComparison.Ordinal) == true,
            "Replace did not preserve the authored line ending.");
        query.Focus();
        SendKeys.SendWait("{ESC}");
        Require(!panel.Visible && text.Focused, "Closing Find did not restore editor focus.");
        SendKeys.SendWait("^z");
        Require(editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("🐝marker\r\n", StringComparison.Ordinal) == true,
            "Undo did not restore the source match.");
        Application.DoEvents();
        var changes = new List<HickoryEditor.WorkspaceEdit>();
        editor.WorkspaceSourceEdited += changes.Add;
        var baseline = editor.WorkspaceRevision;
        var originalSelection = editor.SourceSelection;
        editor.OpenFind();
        var replaceAll = panel.Controls.OfType<Button>().Single(button => button.Text == "Replace all");
        editor.ReadOnly = true;
        Require(!replaceAll.Enabled, "Read-only source allowed Replace All.");
        editor.ReadOnly = false;
        replacement.Text = "\uFEFFé all";
        replaceAll.PerformClick();
        WaitUntil(() => changes.Count == 1, "Replace All did not deliver one workspace batch.");
        Require(changes[0].BaseRevision == baseline && changes[0].Batch is [var first, var last] &&
            first.Start == 65_534 && last.Start == tail && first.Text == replacement.Text && last.Text == replacement.Text,
            "Replace All delivered the wrong offsets or consumed more than one workspace revision.");
        Require(editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("\uFEFFé all\r\n", StringComparison.Ordinal) == true,
            "Replace All changed the authored line ending or the leading U+FEFF.");
        query.Focus();
        SendKeys.SendWait("{ESC}");
        SendKeys.SendWait("^z");
        WaitUntil(() => changes.Count == 2, "Native Undo did not deliver the inverse batch.");
        Require(changes[1].BaseRevision == baseline + 1 && changes[1].Batch?.Count == 2 &&
            editor.SourceSelection == originalSelection && !text.CanUndo &&
            editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("🐝marker\r\n", StringComparison.Ordinal) == true,
            "A single native Undo did not restore the document and selection.");
        SendKeys.SendWait("^y");
        WaitUntil(() => changes.Count == 3, "Native Redo did not deliver the original batch.");
        Require(changes[2].BaseRevision == baseline + 2 && changes[2].Batch?.SequenceEqual(changes[0].Batch!) == true &&
            editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("\uFEFFé all\r\n", StringComparison.Ordinal) == true,
            "Native Redo changed the batch or the authored line ending.");
    }

#if HICK_EDITOR_WEBVIEW2
    private static void KaTexPreview()
    {
        const string source = "Opening\r\n\r\n$$\r\nx^2 + y^2\r\n$$\r\n";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source)) { Dock = DockStyle.Fill };
        using var form = new Form { ClientSize = new Size(560, 320) };
        form.Controls.Add(editor);
        form.Show();
        var field = Input(editor);
        editor.ConfigureMarkdownPreviews(true, KatexEquationPreview.CreateFactory());
        Require(field.Text.Contains("x^2 + y^2") && !field.Controls.ContainsKey("markdown-2"),
            "The packaged renderer blocked initial source.");
        var watch = Stopwatch.StartNew();
        while (field.Controls["markdown-2"] is not { Visible: true } && watch.ElapsedMilliseconds < 15000)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(field.Controls["markdown-2"] is { Visible: true }, "The packaged KaTeX view did not render.");
        Require(editor.RevealSourceOffset(source.IndexOf("x^2", StringComparison.Ordinal)) &&
            editor.ReadSourceLine(3) == "x^2 + y^2\r\n" && !field.Controls.ContainsKey("markdown-2"),
            "Revealing an equation did not expose exact source.");
        Console.WriteLine("Rendered a packaged WinForms KaTeX preview through WebView2.");
    }
#endif

    private static void InlineMarkdownPreviews()
    {
        const string source = "Opening 😀\r\n\r\nAround $x^2$ and $y_1$ remains.\r\n";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        var first = source.IndexOf("$x^2$", StringComparison.Ordinal);
        var second = source.IndexOf("$y_1$", StringComparison.Ordinal);
        var firstName = $"markdown-inline-{first}";
        var secondName = $"markdown-inline-{second}";
        editor.ConfigureMarkdownPreviews(true, renderInlineEquation: formula => new Label { Text = formula });
        Require(field.Text.Contains("$x^2$ and $y_1$"), "The inline index blocked the source text.");
        var watch = Stopwatch.StartNew();
        while ((!field.Controls.ContainsKey(firstName) || !field.Controls.ContainsKey(secondName)) &&
               watch.ElapsedMilliseconds < 4500)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(field.Controls[firstName] is Label { Text: "x^2", Enabled: false } left &&
                field.Controls[secondName] is Label { Text: "y_1" } right && left.Right < right.Left,
            "Two inline formulas on one native row lost their independent source bounds.");
        Require(editor.RevealSourceOffset(first + 1) && !field.Controls.ContainsKey(firstName) &&
                field.Controls.ContainsKey(secondName) && editor.ReadSourceLine(2) == "Around $x^2$ and $y_1$ remains.\r\n",
            "Revealing one inline formula changed its neighbor or the exact source.");
    }

    private static void WrappedInlineMarkdownPreviews()
    {
        const string head = "Lead $early$ ";
        var source = head + string.Concat(Enumerable.Repeat("aa bb cc dddd eeeeee ", 60)) + " $late$ \r\nlast 😀";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var font = new Font(FontFamily.GenericMonospace, 12);
        field.Font = font;
        using var form = Mount(editor, field);
        form.ClientSize = new Size(300, 145);
        Require(editor.SetSoftWrap(SoftWrap.Prose) && editor.RevealSourceOffset(0), "Could not open wrapped prose.");
        editor.ConfigureMarkdownPreviews(true, renderInlineEquation: formula => new Label { Text = formula });

        bool Visible(string formula)
        {
            var name = $"markdown-inline-{source.IndexOf($"${formula}$", StringComparison.Ordinal)}";
            return field.Controls[name] is Label { Visible: true };
        }
        bool Until(Func<bool> ready)
        {
            var timeout = Stopwatch.StartNew();
            while (!ready() && timeout.ElapsedMilliseconds < 4500)
            {
                Application.DoEvents();
                Thread.Sleep(2);
            }
            return ready();
        }

        Require(Until(() => Visible("early")) && !Visible("late"), "The opening continuation lost its formula.");
        Require(editor.RevealSourceOffset(source.Length) && Until(() => Visible("late")) && !Visible("early"),
            "Scrolling within the same authored line exposed the wrong formula.");
        Require(editor.ReadSourceLine(0) == source[..(source.IndexOf('\n') + 1)],
            "Displaying a continuation changed its authored source or CRLF.");
    }

    private static void OpeningMarkdownReplay(string fixture)
    {
        const string opening = "Start 😀 $x^2$\r\n\r\n| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\n";
        var source = opening + string.Concat(Enumerable.Repeat(File.ReadAllText(fixture), 128));
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source)) { Dock = DockStyle.Fill };
        using var form = new Form { ClientSize = new Size(650, 360) };
        form.Controls.Add(editor);
        form.Show();
        var field = Input(editor);

        static bool Until(Func<bool> ready)
        {
            var timeout = Stopwatch.StartNew();
            while (!ready() && timeout.ElapsedMilliseconds < 15_000)
            {
                Application.DoEvents();
                Thread.Sleep(2);
            }
            return ready();
        }

        editor.ConfigureMarkdownPreviews(true, renderInlineEquation: tex => new Label { Text = tex });
        Require(field.Text.Contains("| City | Count |") && !field.Controls.ContainsKey("markdown-opening-2"),
            "The opening scan blocked readable native text.");
        Require(Until(() => field.Controls["markdown-opening-2"] is DataGridView { Visible: true }) &&
            !field.Controls.ContainsKey("markdown-2"), "The opening table did not precede the full index.");
        var openingOffset = opening.IndexOf("$x^2$", StringComparison.Ordinal);
        Require(field.Controls[$"markdown-opening-inline-{openingOffset}"] is Label { Text: "x^2", Visible: true },
            "The opening equation was not placed against the authored span.");
        var preview = (DataGridView)field.Controls["markdown-opening-2"]!;
        var provisional = preview.Rows[0].Cells[1];
        preview.CurrentCell = provisional;
        Require(provisional.ReadOnly && !preview.BeginEdit(false), "The provisional table exposed a writable cell.");

        Require(editor.RevealSourceOffset(opening.IndexOf("City", StringComparison.Ordinal)),
            "Could not reveal the opening heading.");
        field.SelectedText = "New ";
        Require(Until(() => editor.ReadSourceLine(2) == "| New City | Count |\r\n") && editor.RevealSourceOffset(0),
            "The pending scan blocked native input.");
        Require(preview.IsDisposed, "An obsolete opening preview survived the source edit.");
        var selection = editor.SourceSelection;
        var origin = field.GetPositionFromCharIndex(0);
        Require(Until(() => field.Controls["markdown-opening-2"] is DataGridView { Visible: true } current &&
            current.Columns[0].HeaderText == "New City"), "The opening scan did not show the edited heading.");
        Require(Until(() => field.Controls["markdown-2"] is DataGridView { Visible: true }),
            "The updated source never received its exact table.");
        Require(editor.SourceSelection == selection && field.GetPositionFromCharIndex(0) == origin,
            "Upgrading the table moved the native selection or viewport.");

        var table = (DataGridView)field.Controls["markdown-2"]!;
        table.CurrentCell = table.Rows[0].Cells[1];
        Require(!table.CurrentCell.ReadOnly && table.BeginEdit(false), "The full index did not enable the current cell.");
        var edit = (TextBox)table.EditingControl!;
        edit.Text = "27";
        Require(table.EndEdit() && Until(() => editor.ReadSourceLine(4) == "| Oslo | 27 |\r\n"),
            "The table edit did not reach the current source.");
        field.Undo();
        Require(editor.ReadSourceLine(4) == "| Oslo | 3 |\r\n", "Undo did not restore the exact cell.");
        Console.WriteLine("WinForms opened a large Markdown preview, retired it on typing, and upgraded to editable cells.");
    }

    private static void MarkdownPreviews()
    {
        const string opening = "Start 😀\r\n\r\n| Name | Count |\r\n| --- | --- |\r\n| Oslo | **2** |\r\n\r\n$$\r\nx^2\r\n$$\r\n";
        var source = opening + string.Concat(Enumerable.Repeat("filler\r\n", 200)) + "\r\n$$z^2$$\r\n";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source)) { Dock = DockStyle.Fill };
        using var form = new Form { ClientSize = new Size(560, 320) };
        form.Controls.Add(editor);
        form.Show();
        var field = Input(editor);
        editor.ConfigureMarkdownPreviews(true, formula => new Label { Text = formula });
        Require(field.Text.Contains("x^2") && !field.Controls.ContainsKey("markdown-2"),
            "Source should be available before preview installation.");
        var timer = Stopwatch.StartNew();
        while (!field.Controls.ContainsKey("markdown-6") && timer.ElapsedMilliseconds < 4500)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        var table = field.Controls["markdown-2"] as DataGridView;
        Require(table?.Rows[0].Cells[0].Value is "Oslo", "The native grid did not render the discovered table.");
        Require(field.Controls["markdown-6"] is Label { Text: "x^2" } && !field.Controls.OfType<Label>().Any(label => label.Text == "z^2"),
            "Only a visible display equation should mount.");
        var selection = editor.SourceSelection;
        table!.CurrentCell = table.Rows[0].Cells[0];
        Require(table.Rows[0].Cells[1].ReadOnly, "Cells with inline formatting must stay editable through source.");
        form.Activate();
        table.Focus();
        Require(table.BeginEdit(false), "A literal data cell must be editable.");
        var edit = table.EditingControl as TextBox ?? throw new InvalidOperationException("Native cell editor did not mount.");
        edit.Text = "Lyon | France";
        SendKeys.SendWait("{ENTER}");
        Application.DoEvents();
        Require(table.IsCurrentCellInEditMode && editor.ReadSourceLine(4) == "| Oslo | **2** |\r\n",
            "A cell separator changed the source.");
        edit.Text = "Lyon 🦔";
        SendKeys.SendWait("{ENTER}");
        Application.DoEvents();
        Require(editor.ReadSourceLine(4) == "| Lyon 🦔 | **2** |\r\n" && editor.SourceSelection == selection,
            "A grid edit did not preserve the rest of the source and its selection.");
        field.Undo();
        Require(editor.ReadSourceLine(4) == "| Oslo | **2** |\r\n", "Document Undo skipped the table edit.");
        timer.Restart();
        while (!field.Controls.ContainsKey("markdown-6") && timer.ElapsedMilliseconds < 4500)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(field.Controls.ContainsKey("markdown-6"), "Preview did not reindex after Undo.");
        Require(editor.RevealSourceOffset(opening.IndexOf("x^2", StringComparison.Ordinal)) &&
            !field.Controls.ContainsKey("markdown-6") && editor.ReadSourceLine(7) == "x^2\r\n",
            "Entering the preview did not expose the exact source.");
        editor.ConfigureMarkdownPreviews(false);
        Require(!field.Controls.OfType<DataGridView>().Any(), "Disabling previews kept an obsolete grid.");
        Console.WriteLine("Mounted Markdown tables and equations from a Rust snapshot in WinForms.");
    }

    private static void Replay(string destination)
    {
        const string source = "one café 😀\nsecond line\n";
        string[] keys = ["", "x", "{LEFT}", "+{RIGHT}", "{BACKSPACE}", "{ENTER}"];
        using var reference = new RichTextBox()
        {
            Dock = DockStyle.Fill, Multiline = true, WordWrap = false,
            DetectUrls = false, AcceptsTab = true, HideSelection = false,
            ScrollBars = RichTextBoxScrollBars.Horizontal, Text = source,
        };
        var expected = CaptureReplay(reference, reference, keys, "native", destination);

        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        var actual = CaptureReplay(editor, field, keys, "rust", destination);
        Require(expected.SequenceEqual(actual), "The WinForms text, selection geometry or pointer trace differed.");
        Require(actual[^1].Text == "one\n café 😀\nsecond line\n", "The native key replay missed a step.");
        Require(editor.ReadSourceLine(0) == "one\n", "The Rust snapshot missed the Return edit.");
        Require(actual[^2].IBeam == true && actual[^2].PointerOffset is int hit &&
            actual[^2].Text.AsSpan(hit).StartsWith("econd", StringComparison.Ordinal),
            "Hover did not use the native text cursor and hit the requested glyph.");
        Require(actual[^1].Text.Substring(actual[^1].Selection, actual[^1].SelectedUnits) == "econd"
            && editor.SourceSelection == ((long)actual[^1].Selection, (long)actual[^1].SelectedUnits),
            "The native drag did not select the expected authored text.");
        for (var i = 0; i < expected.Count; i++)
        {
            var native = File.ReadAllBytes(Path.Combine(destination, $"native-{i}.png"));
            var rust = File.ReadAllBytes(Path.Combine(destination, $"rust-{i}.png"));
            Require(native.AsSpan().SequenceEqual(rust), $"The WinForms images differ at step {i}.");
        }
        File.WriteAllText(Path.Combine(destination, "trace.json"), JsonSerializer.Serialize(new
        {
            Native = expected, Rust = actual,
        }));
        Console.WriteLine($"Matched {actual.Count} native WinForms text, selection, pointer and pixel states.");
    }

    private static List<State> CaptureReplay(Control surface, RichTextBox field, string[] keys,
                                              string name, string destination)
    {
        using var form = Mount(surface, field);
        field.Select(3, 0);
        var states = new List<State>();
        void Record(int? pointerOffset = null, bool? iBeam = null)
        {
            Application.DoEvents();
            var position = field.GetPositionFromCharIndex(field.SelectionStart);
            states.Add(new State(field.Text, field.SelectionStart, field.SelectionLength,
                position.X, position.Y, pointerOffset, iBeam));
            SaveViewport(surface, field, Path.Combine(destination, $"{name}-{states.Count - 1}.png"));
        }
        foreach (var key in keys)
        {
            if (key.Length > 0) SendKeys.SendWait(key);
            Record();
        }

        var line = field.Text.IndexOf("second line", StringComparison.Ordinal);
        Require(line >= 0, "The native pointer fixture lost its target line.");
        var from = field.GetPositionFromCharIndex(line + 1);
        var to = field.GetPositionFromCharIndex(line + 6);
        from.Offset(1, Math.Max(1, field.Font.Height / 2));
        to.Offset(1, Math.Max(1, field.Font.Height / 2));
        Require(field.ClientRectangle.Contains(from) && field.ClientRectangle.Contains(to),
            "The pointer targets fell outside the RichEdit viewport.");
        const int mouseMove = 0x0200, leftDown = 0x0201, leftUp = 0x0202;
        const int setCursor = 0x0020, hitClient = 1, leftButton = 1;
        static nint MouseLocation(Point point) => unchecked((int)((uint)(ushort)point.X | (uint)(ushort)point.Y << 16));
        var previousPointer = Cursor.Position;
        try
        {
            Cursor.Position = field.PointToScreen(from);
            SendMessage(field.Handle, setCursor, field.Handle, hitClient | (mouseMove << 16));
            Record(field.GetCharIndexFromPosition(from), Cursor.Current?.Handle == Cursors.IBeam.Handle);
            SendMessage(field.Handle, leftDown, leftButton, MouseLocation(from));
            try
            {
                Cursor.Position = field.PointToScreen(to);
                SendMessage(field.Handle, mouseMove, leftButton, MouseLocation(to));
            }
            finally { SendMessage(field.Handle, leftUp, 0, MouseLocation(to)); }
            Record();
        }
        finally { Cursor.Position = previousPointer; }
        form.Controls.Remove(surface);
        return states;
    }

    private static void LiveRoomReconnect(Uri address, string capture)
    {
        Require(address.IsLoopback && address.Scheme == "ws",
            "The reconnect witness needs a disposable ws:// loopback room.");
        const string saved = "one 😀\r\nsecond café\r\n";
        const int localActor = 91, peerActor = 92;
        using var local = HickoryEditor.CreateReplica(localActor, Encoding.UTF8.GetBytes(saved));
        using var peer = HickoryEditor.CreateReplica(peerActor);
        using var form = new Form
        {
            Text = "Hickory live room verification", ClientSize = new Size(730, 240),
            StartPosition = FormStartPosition.CenterScreen
        };
        using var panes = new SplitContainer { Dock = DockStyle.Fill };
        form.Controls.Add(panes);
        local.Dock = peer.Dock = DockStyle.Fill;
        panes.Panel1.Controls.Add(local);
        panes.Panel2.Controls.Add(peer);
        using var listener = new TcpListener(IPAddress.Loopback, 0);
        listener.Start();
        var relayAddress = new UriBuilder(address)
        {
            Host = IPAddress.Loopback.ToString(), Port = ((IPEndPoint)listener.LocalEndpoint).Port
        }.Uri;
        using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(60));
        using var initialRelay = CancellationTokenSource.CreateLinkedTokenSource(deadline.Token);
        Exception? failure = null;
        var finished = false;
        form.FormClosing += (_, closing) =>
        {
            if (finished) return;
            closing.Cancel = true;
            deadline.Cancel();
        };
        form.Shown += async (_, _) =>
        {
            var left = Input(local);
            var right = Input(peer);
            var localState = ReplicaRoomState.Connecting;
            var peerState = ReplicaRoomState.Connecting;
            var observedOffline = false;
            var relay = ForwardRoom(listener, address, initialRelay.Token);
            var joiningLocal = local.RunReplicaRoomAsync(relayAddress, state =>
            {
                localState = state;
                observedOffline |= state == ReplicaRoomState.Offline;
            }, deadline.Token);
            var joiningPeer = peer.RunReplicaRoomAsync(address, state => peerState = state, deadline.Token);
            static string Source(HickoryEditor editor) => string.Concat(
                Enumerable.Range(0, checked((int)editor.SourceLineCount)).Select(line => editor.ReadSourceLine(line)));
            string lastMilestone = "mount";
            async Task WaitFor(string milestone, Func<bool> reached)
            {
                lastMilestone = milestone;
                while (!reached())
                {
                    if (joiningLocal.IsCompleted) await joiningLocal;
                    if (joiningPeer.IsCompleted) await joiningPeer;
                    if (relay.IsCompleted) await relay;
                    await Task.Delay(25, deadline.Token);
                }
                File.AppendAllLines(Path.Combine(capture, "milestones.txt"), [milestone]);
            }
            Task Converged(string milestone, string expected) => WaitFor(milestone, () =>
                localState == ReplicaRoomState.Synced && peerState == ReplicaRoomState.Synced &&
                Source(local) == expected && Source(peer) == expected);
            try
            {
                form.Activate();
                await Converged("Both controls admitted the saved bytes", saved);
                Require(!local.ReadOnly && !peer.ReadOnly && !left.CanUndo && !right.CanUndo,
                    "Initial room admission was not writable and history-free.");
                Require(right.Focus() && peer.RevealSourceOffset(8), "Could not place the peer caret.");
                await WaitFor("Peer caret visible to the local editor", () => local.PeerCaretOffset(peerActor) == 8);
                Require(local.RevealSourceOffset(0) && peer.RevealSourceOffset(saved.Length - 2),
                    "Could not position both initial edits.");
                left.SelectedText = "local ";
                right.SelectedText = " peer";
                var peerOnly = saved.Insert(saved.Length - 2, " peer");
                var combined = "local " + peerOnly;
                await Converged("Concurrent native edits converged", combined);
                left.Undo();
                await Converged("Native Undo kept the peer edit", peerOnly);
                left.Redo();
                await Converged("Native Redo restored the local edit", combined);

                Require(left.Focus() && local.RevealSourceOffset(0), "Could not publish the local caret.");
                await WaitFor("Local caret visible to the peer", () => peer.PeerCaretOffset(localActor) == 0);
                initialRelay.Cancel();
                await relay;
                await WaitFor("Lost socket and remote caret removal", () =>
                    observedOffline && peer.PeerCaretOffset(localActor) is null);
                Require(!local.ReadOnly && local.RevealSourceOffset(combined.Length),
                    "The admitted editor could not edit after its connection dropped.");
                left.SelectedText = "offline\r\n";
                Require(peer.RevealSourceOffset(0), "Could not place the connected peer edit.");
                right.SelectedText = "online ";
                var online = "online " + combined;
                await WaitFor("Edits accumulated on both sides of the interruption", () =>
                    Source(local) == combined + "offline\r\n" && Source(peer) == online);

                relay = ForwardRoom(listener, address, deadline.Token);
                await Converged("Same mounted controls recovered over WebSocket", online + "offline\r\n");
                Require(right.Focus() && peer.RevealSourceOffset(0), "Could not republish the peer caret.");
                await WaitFor("Peer caret returned after reconnect", () => local.PeerCaretOffset(peerActor) == 0);
                left.Undo();
                await Converged("Undo removed only the offline local edit", online);
                left.Redo();
                await Converged("Redo restored the offline edit on both controls", online + "offline\r\n");
                SaveViewport(local, left, Path.Combine(capture, "local.png"));
                SaveViewport(peer, right, Path.Combine(capture, "peer.png"));
                File.WriteAllText(Path.Combine(capture, "converged.md"), Source(local));
            }
            catch (Exception error) { failure = new InvalidOperationException(lastMilestone, error); }
            finally
            {
                deadline.Cancel();
                try { await Task.WhenAll(joiningLocal, joiningPeer, relay); }
                catch (Exception error) { failure ??= error; }
                finished = true;
                form.Close();
            }
        };
        Application.Run(form);
        if (failure is not null) throw failure;
        Require(File.Exists(Path.Combine(capture, "converged.md")), "The room witness ended before convergence.");
    }

    private static async Task ForwardRoom(TcpListener listener, Uri address, CancellationToken token)
    {
        try
        {
            while (!token.IsCancellationRequested)
            {
                using var client = await listener.AcceptTcpClientAsync(token);
                using var server = new TcpClient();
                await server.ConnectAsync(address.Host, address.Port, token);
                using var copy = CancellationTokenSource.CreateLinkedTokenSource(token);
                using var from = client.GetStream();
                using var to = server.GetStream();
                var send = from.CopyToAsync(to, copy.Token);
                var receive = to.CopyToAsync(from, copy.Token);
                await Task.WhenAny(send, receive);
                copy.Cancel();
                try { await Task.WhenAll(send, receive); }
                catch (IOException) { } // Socket shutdown ends this relay, then the listener can accept a reconnect.
                catch (OperationCanceledException) when (copy.IsCancellationRequested) { }
            }
        }
        catch (OperationCanceledException) when (token.IsCancellationRequested) { }
    }

    private static void CheckWindowsLineEndings()
    {
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes("a😀\r\nb\r\n"));
        var field = Input(editor);
        using var form = Mount(editor, field);
        field.Select(1, 2);
        SendKeys.SendWait("x");
        SendKeys.SendWait("{ENTER}");
        Application.DoEvents();
        Require(editor.ReadSourceLine(0) == "ax\r\n" && editor.ReadSourceLine(1) == "\r\n",
            "The native edit did not preserve CRLF after replacing emoji.");
        SendKeys.SendWait("^z");
        Require(editor.ReadSourceLine(1) == "b\r\n", "Undo did not restore the source line break.");
        field.Undo();
        Require(editor.ReadSourceLine(0) == "a😀\r\n" && field.SelectionStart == 1 && field.SelectionLength == 2,
            "The RichEdit Undo command did not restore the emoji and its selection.");
        Require(field.CanRedo, "The RichEdit command query missed the available source redo.");
        field.Redo();
        Require(editor.ReadSourceLine(0) == "ax\r\n", "The RichEdit Redo command missed the source edit.");
        field.ReadOnly = true;
        SendKeys.SendWait("^z");
        Require(!field.CanUndo && editor.ReadSourceLine(0) == "ax\r\n", "Read-only history changed the source.");
    }

    private static void ReplicaHistory(SoftWrap wrap)
    {
        using var local = HickoryEditor.CreateReplica(10);
        local.ReadOnly = true;
        using var peer = HickoryEditor.CreateReplica(20);
        var a = Input(local);
        var b = Input(peer);
        using var formA = Mount(local, a);
        using var formB = Mount(peer, b);
        Require(local.SetSoftWrap(wrap) && peer.SetSoftWrap(wrap), "Could not set replica wrapping.");
        var outgoing = new List<byte[]>();
        var incoming = new List<byte[]>();
        local.ReplicaUpdateProduced += outgoing.Add;
        peer.ReplicaUpdateProduced += incoming.Add;

        b.SelectedText = "🐝";
        var seed = peer.ReplicaUpdateSince(local.ReplicaStateVector()!)!;
        Require(local.ApplyReplicaUpdate(seed) == ReplicaMergeResult.Applied && !a.CanUndo,
            "The seed entered local history.");
        local.ReadOnly = false;
        Require(!a.CanUndo, "The remote seed appeared on enabling writes.");
        Require(local.RevealSourceOffset(0), "Could not place the local caret.");
        a.SelectedText = "ab";
        Require(outgoing.Count == 1 && peer.ApplyReplicaUpdate(outgoing[0]) == ReplicaMergeResult.Applied,
            "The local edit did not reach the peer.");
        Require(peer.RevealSourceOffset(1), "Could not place the interleaved peer caret.");
        b.SelectedText = "é";
        Require(incoming.Count == 2 && local.ApplyReplicaUpdate(incoming[^1]) == ReplicaMergeResult.Applied &&
            local.ReadSourceLine(0) == "aéb🐝" && a.CanUndo, "The peer edit lost local history.");
        Require(local.ApplyReplicaUpdate(incoming[^1]) == ReplicaMergeResult.Unchanged && outgoing.Count == 1,
            "A duplicate peer update was echoed.");
        a.ReadOnly = true;
        Require(!a.CanUndo, "Read-only RichEdit allowed replica Undo.");
        a.Undo();
        Require(outgoing.Count == 1, "Read-only Undo emitted a packet.");
        a.ReadOnly = false;
        a.Undo();
        Require(outgoing.Count == 2 && local.ReadSourceLine(0) == "é🐝" && a.CanRedo &&
            peer.ApplyReplicaUpdate(outgoing[^1]) == ReplicaMergeResult.Applied && peer.ReadSourceLine(0) == "é🐝",
            "Native Undo did not preserve the interleaved peer edit.");
        a.Redo();
        Require(outgoing.Count == 3 && peer.ApplyReplicaUpdate(outgoing[^1]) == ReplicaMergeResult.Applied &&
            local.ReadSourceLine(0) == "aéb🐝" && peer.ReadSourceLine(0) == "aéb🐝" && !a.CanRedo,
            "Native Redo did not reconverge.");
        Console.WriteLine($"WinForms {wrap} replicas preserved peer text through native Undo and Redo.");
    }

    private static void SavedRoomPreview(Uri address)
    {
        const string saved = "one 😀\r\nsecond café\r\n";
        using var editor = HickoryEditor.CreateReplica(90, Encoding.UTF8.GetBytes(saved));
        using var form = new Form { ClientSize = new Size(560, 240) };
        editor.Dock = DockStyle.Fill;
        form.Controls.Add(editor);
        using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(15));
        Exception? failure = null;
        var synced = false;
        form.Shown += async (_, _) =>
        {
            try
            {
                var field = Input(editor);
                Require(editor.ReadOnly && editor.ReadSourceLine(0) == "one 😀\r\n" &&
                    editor.RevealSourceOffset(4), "The saved preview was unavailable before connecting.");
                var text = field.Text;
                var selection = editor.SourceSelection;
                await editor.RunReplicaRoomAsync(address, state =>
                {
                    if (state != ReplicaRoomState.Synced) return;
                    Require(!editor.ReadOnly && field.Text == text && editor.SourceSelection == selection && !field.CanUndo,
                        "Admission replaced the saved text window, changed its caret, or introduced history.");
                    synced = true;
                    deadline.Cancel();
                }, deadline.Token);
            }
            catch (Exception error) { failure = error; }
            finally { form.Close(); }
        };
        Application.Run(form);
        if (failure is not null) throw new InvalidOperationException("Preview admission failed.", failure);
        Require(synced, "The saved room preview was never admitted.");
    }

    private static void ContextualCodeWrapping()
    {
        const int padding = 36_000;
        var marker = string.Concat(Enumerable.Repeat("alpha,beta,", 9)) + "🐝tail";
        var prefix = "/*\r\n" + string.Concat(Enumerable.Repeat("quoted, text.\r\n", padding));
        var source = prefix + marker + "\r\n*/\r\n" + marker;
        var caret = prefix.Length + 5;
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var font = new Font(FontFamily.GenericMonospace, 12);
        field.Font = font;
        using var form = Mount(editor, field);
        form.ClientSize = new Size(240, 250);
        Require(editor.RevealSourceOffset(caret) && editor.SetSoftWrap(SoftWrap.Code), "Could not mount wrapped code.");
        var intact = "\n" + marker + "\n*/\n";
        bool HasContext()
        {
            var text = field.Text.Replace("\r\n", "\n", StringComparison.Ordinal);
            var close = text.IndexOf(intact, StringComparison.Ordinal);
            return close >= 0 && !text[(close + intact.Length)..].Contains(marker);
        }
        var deadline = Stopwatch.StartNew();
        while (!HasContext() && deadline.ElapsedMilliseconds < 5000)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(HasContext() && editor.SourceSelection == ((long)caret, 0L) &&
            editor.ReadSourceLine(padding + 1) == marker + "\r\n",
            "Background wrapping moved the caret or lost the multiline context and CRLF.");
        Console.WriteLine("WinForms applied a large background code index without moving the source caret.");
    }

    private static void BalancedWrapping(string readme)
    {
        var prose = string.Concat(Enumerable.Repeat("aa bb cc dddd eeeeee ", 8)).TrimEnd();
        var authored = prose + "\r\nlast 😀";
        using (var editor = new HickoryEditor(Encoding.UTF8.GetBytes(authored)))
        {
            var field = Input(editor);
            using var font = new Font(FontFamily.GenericMonospace, 12);
            field.Font = font;
            using var form = Mount(editor, field);
            form.ClientSize = new Size(244, 216);
            Require(editor.SetSoftWrap(SoftWrap.Prose), "WinForms refused balanced wrapping.");
            Application.DoEvents();
            var seam = field.Text.IndexOf('\n');
            Require(seam is > 1 && seam < prose.Length &&
                field.GetPositionFromCharIndex(seam + 1).Y > field.GetPositionFromCharIndex(0).Y,
                "WinForms did not display a continuation line.");
            var projection = field.Text;
            foreach (var local in new[] { seam, seam + 1 })
            {
                field.Select(local, 0);
                var row = field.GetLineFromCharIndex(local);
                Require(editor.SourceSelection == ((long)seam, 0L), "The wrap sides did not share a source boundary.");
                form.ClientSize = new Size(244, local == seam ? 232 : 216);
                Application.DoEvents();
                Require(field.Text == projection && field.SelectionStart == local &&
                    field.GetLineFromCharIndex(field.SelectionStart) == row,
                    "Reflow moved the RichEdit caret to the other side of the wrap.");
                SendKeys.SendWait("x");
                Application.DoEvents();
                Require(editor.ReadSourceLine(0) == prose.Insert(seam, "x") + "\r\n",
                    "The new key did not edit the shared wrap offset.");
                field.Undo();
                Application.DoEvents();
                Require(editor.ReadSourceLine(0) == prose + "\r\n" && field.SelectionStart == local,
                    "Undo did not restore the RichEdit caret's wrap side.");
            }
            var position = field.GetPositionFromCharIndex(seam + 2);
            var point = unchecked((int)((uint)(ushort)(position.X + 1) | (uint)(ushort)position.Y << 16));
            SendMessage(field.Handle, 0x0201, 1, point);
            SendMessage(field.Handle, 0x0202, 0, point);
            Require(editor.SourceSelection == ((long)(seam + 1), 0L), "A continuation click missed source.");
            SendKeys.SendWait("x");
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == prose.Insert(seam + 1, "x") + "\r\n",
                "A continuation edit wrote a projected offset or changed CRLF.");
            field.Undo();
            Application.DoEvents();
            Require(editor.RevealSourceOffset(seam), "Could not restore the first continuation caret.");
            SendKeys.SendWait("{BACKSPACE}");
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == prose.Remove(seam - 1, 1) + "\r\n",
                "Backspace deleted only the display break.");
            field.Undo();
            editor.SelectAllSource();
            field.Copy();
            Require(Clipboard.GetText(TextDataFormat.UnicodeText) == authored, "Copy included visual breaks.");
            Require(editor.SetSoftWrap(SoftWrap.Off) && field.Text == authored.Replace("\r\n", "\n", StringComparison.Ordinal)
                && editor.SourceSelection == (0L, (long)authored.Length), "Toggling wrap changed source or selection.");
        }

        const string code = "send(firstArgument, \"keep, 😀 intact\", thirdArgument, fourthArgument, last)";
        var longRow = string.Concat(Enumerable.Repeat(code + "; ", 320)) + "exactTail";
        using (var editor = new HickoryEditor(Encoding.UTF8.GetBytes(longRow + "\r\nFollowing line.")))
        {
            var field = Input(editor);
            using var font = new Font(FontFamily.GenericMonospace, 10);
            field.Font = font;
            using var form = Mount(editor, field);
            form.ClientSize = new Size(450, 216);
            Require(editor.SetSoftWrap(SoftWrap.Code), "WinForms refused wrapping the complete long code row.");
            Application.DoEvents();
            Require(field.Text.Count(c => c == '\n') > 100 && field.TextLength <= 65_536 &&
                field.Text.Split('\n').Count(row => row.Contains("\"keep, 😀 intact\"", StringComparison.Ordinal)) == 320,
                "The native long row lost its code breaks or split an emoji string.");
            var offset = longRow.Length - "exactTail".Length;
            Require(editor.RevealSourceOffset(offset), "WinForms could not reveal the wrapped source tail.");
            SendKeys.SendWait("x");
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == longRow.Insert(offset, "x") + "\r\n",
                "The native long continuation edit missed its authored offset.");
            field.Undo();
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == longRow + "\r\n", "Native Undo changed the long row.");
        }
        var demo = File.ReadAllText(readme);
        var bytes = Encoding.UTF8.GetBytes(string.Concat(Enumerable.Repeat(demo, 128)) + "\r\n" + code);
        using var large = new HickoryEditor(bytes);
        var largeField = Input(large);
        using var fixedFont = new Font(FontFamily.GenericMonospace, 10);
        largeField.Font = fixedFont;
        using var surface = Mount(large, largeField);
        surface.ClientSize = new Size(278, 216);
        Require(large.SetSoftWrap(SoftWrap.Code), "WinForms refused code wrapping.");
        var last = large.SourceLineCount - 1;
        large.ScrollToSourceLine(last, moveCaret: true);
        Application.DoEvents();
        var displayed = largeField.Text[largeField.Text.LastIndexOf("send(", StringComparison.Ordinal)..];
        Require(largeField.TextLength < 65_536 && displayed.Contains("\n  ", StringComparison.Ordinal) &&
            displayed.Contains("\"keep, 😀 intact\"", StringComparison.Ordinal),
            "The native .NET tail lost continuation indentation or split a quoted string.");
        SendKeys.SendWait("x");
        Application.DoEvents();
        Require(large.ReadSourceLine(last) == "x" + code, "The bounded WinForms tail edit missed source.");
        Console.WriteLine($"The native WinForms wrap replay edited the {bytes.Length}-byte .NET fixture.");
    }

    private static void CompositionReplay()
    {
        const int startComposition = 0x010d, endComposition = 0x010e;
        const string source = "aa bb cc dddd 😀 eeeeee ff gggggg\r\nlast";
        const string emoji = "😀", chosen = "仮";
        var at = source.IndexOf(emoji, StringComparison.Ordinal);
        var line = source[..(source.IndexOf('\n') + 1)];
        foreach (var policy in new[] { SoftWrap.Off, SoftWrap.Prose })
        {
            using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
            var field = Input(editor);
            using var form = Mount(editor, field);
            form.ClientSize = new Size(160, 180);
            Require(editor.SetSoftWrap(policy), "Could not set the RichEdit composition fixture wrap mode.");
            Application.DoEvents();
            Require((field.Text.Count(c => c == '\n') > 1) == (policy == SoftWrap.Prose),
                "The RichEdit fixture did not mount its expected wrap projection.");
            var initial = ((long)at, (long)emoji.Length);
            var local = field.Text.IndexOf(emoji, StringComparison.Ordinal);
            Require(local >= 0, "The source emoji was missing from the RichEdit projection.");
            field.Select(local, emoji.Length);
            Require(editor.SourceSelection == initial, "The RichEdit fixture selected the wrong source range.");

            // Replay the composition boundaries and the intervening native text changes.
            SendMessage(field.Handle, startComposition, 0, 0);
            var prior = emoji;
            foreach (var candidate in new[] { "候補", chosen })
            {
                field.Select(local, prior.Length);
                field.SelectedText = candidate;
                prior = candidate;
                Require(editor.ReadSourceLine(0) == line && editor.SourceSelection == initial && !field.CanUndo,
                    "A private RichEdit candidate changed source, selection, or Undo.");
            }
            SendMessage(field.Handle, endComposition, 0, 0);
            Application.DoEvents();
            var committed = line[..at] + chosen + line[(at + emoji.Length)..];
            Require(editor.ReadSourceLine(0) == committed && editor.ReadSourceLine(1) == "last",
                "RichEdit composition committed a different source range or CRLF.");
            field.Undo();
            Require(editor.ReadSourceLine(0) == line && editor.SourceSelection == initial && !field.CanUndo,
                "One RichEdit Undo did not restore the exact selection and bytes.");
            field.Redo();
            Require(editor.ReadSourceLine(0) == committed, "RichEdit Redo did not restore the committed candidate.");
        }
        Console.WriteLine("Verified RichEdit composition message replay, exact CRLF commit, and single-step Undo in both wrap modes.");
    }

    private static void LargePaste()
    {
        var prefix = string.Concat(Enumerable.Repeat("one café 😀\r\n", 4_000));
        var source = prefix + "TAIL\r\nlast";
        var replacement = string.Concat(Enumerable.Repeat("clipboard 🐝\r\n", 4_000));
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        Require(editor.RevealSourceOffset(prefix.Length), "Could not reveal the distant paste target.");
        field.Select(field.SelectionStart, 4);
        var before = editor.SourceSelection;
        Require(before == ((long)prefix.Length, 4L), "The native selection missed the source tail.");
        field.MaxLength = 32_768;
        Clipboard.SetText(replacement, TextDataFormat.UnicodeText);
        SendMessage(field.Handle, 0x0302, 0, 0);
        string ReadSource() => string.Concat(Enumerable.Range(0, checked((int)editor.SourceLineCount))
            .Select(line => editor.ReadSourceLine(line)));
        Require(ReadSource() == prefix + replacement + "\r\nlast" && field.TextLength <= 32_768,
            "Oversized Paste lost clipboard content or exceeded the native window budget.");
        Require(editor.SourceSelection == ((long)prefix.Length + replacement.Length, 0L),
            "Oversized Paste lost its source caret.");
        field.Undo();
        Require(ReadSource() == source && editor.SourceSelection == before && Input(editor) == field,
            "Undo did not restore the exact source and selection in place.");
        Console.WriteLine("Verified oversized WinForms Paste, bounded native text, exact source, and Undo.");
    }

    private static void WholeDocumentSelection()
    {
        const string row = "one café 😀\r\n";
        var source = string.Concat(Enumerable.Repeat(row, 6_000)) + "last";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        SendKeys.SendWait("^a");
        Require(editor.SourceSelection == (0L, (long)source.Length) &&
                field.SelectionLength == field.TextLength && field.TextLength <= 32_768,
            "Select All did not retain the full source range and bounded native highlight.");
        editor.ScrollToSourceLine(editor.SourceLineCount - 1);
        Application.DoEvents();
        Require(editor.SourceSelection == (0L, (long)source.Length) &&
                field.Text.EndsWith("last", StringComparison.Ordinal) && field.SelectionLength == field.TextLength,
            "A viewport jump lost the whole-document selection.");
        field.Copy();
        Require(Clipboard.GetText(TextDataFormat.UnicodeText) == source,
            "RichEdit Copy returned only the mounted slice or changed Unicode or CRLF.");

        field.ReadOnly = true;
        field.Cut();
        Require(editor.ReadSourceLine(0) == row && editor.SourceSelection.Length == source.Length,
            "Read-only Cut changed the source or selection.");
        field.ReadOnly = false;
        SendKeys.SendWait("{DELETE}");
        Require(editor.ReadSourceLine(0) == "" && editor.SourceSelection == (0L, 0L),
            "Delete did not clear the entire selected source.");
        field.Undo();
        Require(editor.SourceSelection == (0L, (long)source.Length) && editor.SourceLineCount == 6_001,
            "Undo did not restore the selection across windows.");
        field.Cut();
        Require(editor.ReadSourceLine(0) == "" && Clipboard.GetText(TextDataFormat.UnicodeText) == source,
            "Cut did not copy and clear the full source.");
        field.Undo();
        Clipboard.SetText("replacement😀\r\n", TextDataFormat.UnicodeText);
        SendKeys.SendWait("^v");
        Require(editor.ReadSourceLine(0) == "replacement😀\r\n" && editor.SourceLineCount == 2,
            "Paste did not replace the whole selection with the clipboard's exact text.");
        field.Undo();
        KeyPressEventHandler refuse = (_, key) => key.Handled = true;
        field.KeyPress += refuse;
        SendKeys.SendWait("x");
        field.KeyPress -= refuse;
        Require(editor.SourceSelection == (0L, (long)source.Length) && editor.ReadSourceLine(0) == row,
            "A canceled native key event changed the selection or source.");
        SendKeys.SendWait("x");
        Require(editor.ReadSourceLine(0) == "x" && editor.SourceSelection == (1L, 0L),
            "Typing did not replace the whole source selection.");
        field.Undo();
        Require(editor.ReadSourceLine(0) == row && editor.SourceSelection == (0L, (long)source.Length),
            "Undo did not restore the source and selection after typing.");
        const string emoji = "😀";
        SendMessage(field.Handle, 0x0102, emoji[0], 1);
        Require(editor.SourceSelection == (0L, (long)source.Length) && editor.ReadSourceLine(0) == row,
            "A partial surrogate changed the source or selection.");
        SendMessage(field.Handle, 0x0102, emoji[1], 1);
        Require(editor.ReadSourceLine(0) == emoji && editor.SourceSelection == (2L, 0L),
            "A complete surrogate pair did not replace the full selection.");
        field.Undo();
        SendKeys.SendWait("{RIGHT}");
        Require(editor.SourceSelection == ((long)source.Length, 0L),
            "Right did not collapse the document-wide selection to its authored end.");
        Console.WriteLine("Selected, copied, cut, pasted and deleted across WinForms source windows.");
    }

    [DllImport("user32.dll", EntryPoint = "SendMessageW", ExactSpelling = true)]
    private static extern nint SendMessage(nint window, int message, nint wParam, nint lParam);

    private static void OversizedLine(string output)
    {
        var head = new string('a', 65_536);
        var row = head + "😀 marker " + new string('b', 45_000) + " tail";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(row + "\r\nnext\r\n"));
        var field = Input(editor);
        using var form = Mount(editor, field);
        Require(!editor.RevealSourceOffset(head.Length + 1), "A surrogate interior was accepted.");
        Require(editor.RevealSourceOffset(head.Length) && field.Text.Contains("😀 marker") &&
                field.TextLength <= 32_768, "A deep offset could not be revealed within a bounded window.");
        SendKeys.SendWait("{END}");
        Application.DoEvents();
        Require(field.Text.Contains(" tail") && field.TextLength <= 32_768,
            "End did not reveal the authored line end.");
        SendKeys.SendWait("x");
        Application.DoEvents();
        Require(editor.ReadSourceLine(0) == row + "x\r\n", "The tail edit missed the authored end.");
        SaveViewport(editor, field, Path.Combine(output, "oversized-tail.png"));
        SendKeys.SendWait("^z");
        SendKeys.SendWait("{HOME}");
        Application.DoEvents();
        Require(editor.ReadSourceLine(0) == row + "\r\n" && field.SelectionStart == 0 &&
                field.Text.StartsWith("aaaa", StringComparison.Ordinal) && !field.Text.Contains(" tail"),
            "Undo and Home did not recover the source line and beginning.");
        Console.WriteLine("Reached and edited an oversized WinForms line using bounded native windows.");
    }

    private static void WorkspaceSource()
    {
        var source = string.Concat(Enumerable.Repeat("entry 😀 café\r\n", 15_000)) + "tail";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        var delivered = new List<HickoryEditor.WorkspaceEdit>();
        editor.WorkspaceSourceEdited += delivered.Add;
        var end = source.Length;
        SendKeys.SendWait("^{END}");
        Require(editor.SourceSelection == ((long)end, 0L), "Ctrl+End stopped at the end of the native window.");
        SendKeys.SendWait("^{HOME}");
        Require(editor.SourceSelection == (0L, 0L), "Ctrl+Home stopped at the start of the native window.");
        SendKeys.SendWait("^{END}");
        SendKeys.SendWait("x");
        SendKeys.SendWait("^z");
        SendKeys.SendWait("^y");
        Application.DoEvents();
        Require(delivered.SequenceEqual([
            new HickoryEditor.WorkspaceEdit(0, end, end, "x"),
            new HickoryEditor.WorkspaceEdit(1, end, end + 1, ""),
            new HickoryEditor.WorkspaceEdit(2, end, end, "x"),
        ]) && editor.WorkspaceRevision == 3 && field.TextLength <= 32_768,
            "Local edits and history did not publish an exact, ordered source chain.");
        const string incoming = "😀\r\nnew\r\n";
        Require(!editor.SynchronizeWorkspaceSource(2, incoming, 0) &&
                !editor.SynchronizeWorkspaceSource(3, incoming, 1) &&
                !editor.SynchronizeWorkspaceSource(3, incoming, 3) &&
                editor.ReadSourceLine(editor.SourceLineCount - 1) == "tailx",
            "A rejected workspace update changed the current draft.");
        field.SelectedText = "y";
        Require(editor.SynchronizeWorkspaceSource(4, incoming, 4), "The current source could not be reinstalled.");
        Application.DoEvents();
        SendKeys.SendWait("^z");
        Require(delivered.Count == 3 && editor.WorkspaceRevision == 5 &&
                editor.ReadSourceLine(0) == "😀\r\n" && editor.ReadSourceLine(1) == "new\r\n" &&
                editor.SourceSelection == (4L, 0L),
            "A retired notification or undo crossed into the new workspace source.");
        Console.WriteLine("Verified bounded WinForms workspace edits and revision-checked source replacement.");
    }

    private static void LargeFile(string readme, string output)
    {
        var demo = File.ReadAllBytes(readme);
        var end = Encoding.UTF8.GetBytes("\nWindows workload end");
        var data = new byte[checked(demo.Length * 128 + end.Length)];
        for (var i = 0; i < 128; i++) demo.CopyTo(data, i * demo.Length);
        end.CopyTo(data, demo.Length * 128);

        var elapsed = Stopwatch.StartNew();
        using var editor = new HickoryEditor(data);
        var field = Input(editor);
        using var form = Mount(editor, field);
        var openMs = elapsed.Elapsed.TotalMilliseconds;
        var tail = editor.SourceLineCount - 1;
        editor.ScrollToSourceLine(tail, moveCaret: true);
        Application.DoEvents();
        var units = field.TextLength;
        Require(units <= 32_768 && field.Text.EndsWith("Windows workload end", StringComparison.Ordinal),
            "The WinForms host did not load a bounded final window.");
        SendKeys.SendWait("x");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xWindows workload end", "The native edit missed the source tail.");
        editor.ScrollToSourceLine(0);
        Application.DoEvents();
        Require(!field.Text.Contains("Windows workload end", StringComparison.Ordinal),
            "Scrolling away did not replace the tail window.");
        SendKeys.SendWait("y");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xyWindows workload end", "The native key lost the parked caret.");
        editor.ScrollToSourceLine(0);
        Application.DoEvents();
        SendKeys.SendWait("^z");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xWindows workload end" && field.Text.EndsWith("xWindows workload end", StringComparison.Ordinal),
            "Undo did not restore the previous tail edit after a viewport change.");
        SendKeys.SendWait("^z");
        Require(editor.ReadSourceLine(tail) == "Windows workload end", "Undo lost the first edit across windows.");
        SendKeys.SendWait("^y");
        SendKeys.SendWait("^+z");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xyWindows workload end", "Redo did not restore both tail edits.");
        SaveViewport(editor, field, Path.Combine(output, "large-tail.png"));
        Console.WriteLine($"Edited {data.Length} bytes through a {units}-unit native window. Mounted in {openMs:F2} ms.");
    }

    private static void MeasureWorkload(string fixture, string workload, string backend, string output)
    {
        var encoding = new UTF8Encoding(false, true);
        var source = workload switch
        {
            "blazor" => encoding.GetString(File.ReadAllBytes(fixture)),
            "blazor128" => string.Concat(Enumerable.Repeat(encoding.GetString(File.ReadAllBytes(fixture)), 128)),
            "crlf" => string.Concat(Enumerable.Repeat("0123456789abcd\r\n", 1_000_000)),
            "unicode" => string.Concat(Enumerable.Repeat("café 🐝 next ", 1_000_000)),
            _ => throw new ArgumentException("Use workload blazor, blazor128, crlf or unicode."),
        };
        Require(backend is "stock" or "rust", "Use backend stock or rust.");
        Require(source.Length > 24, "Use the full Blazor README for the workload replay.");
        var bytes = encoding.GetBytes(source);
        PrepareCapture(output);
        using var trace = new StreamWriter(Path.Combine(output, "measurements.jsonl")) { AutoFlush = true };
        void Record(object entry) => trace.WriteLine(JsonSerializer.Serialize(entry));
        Record(new
        {
            workload, backend, bytes = bytes.Length, sha256 = Convert.ToHexString(SHA256.HashData(bytes)),
            os = Environment.OSVersion.VersionString, runtime = RuntimeInformation.FrameworkDescription,
            architecture = RuntimeInformation.ProcessArchitecture.ToString(),
        });

        using var font = new Font(FontFamily.GenericMonospace, 10);
        Record(new { phase = "mount" });
        var started = Stopwatch.GetTimestamp();
        using var editor = backend == "rust" ? new HickoryEditor(bytes) : null;
        using var reference = editor is null ? new RichTextBox
        {
            Multiline = true, WordWrap = false, DetectUrls = false, AcceptsTab = true,
            HideSelection = false, ScrollBars = RichTextBoxScrollBars.Both, Text = source,
        } : null;
        var field = editor is null ? reference! : Input(editor);
        Control surface = editor is null ? field : editor;
        field.Font = font;
        field.MaxLength = int.MaxValue;
        using var form = Mount(surface, field);
        surface.Refresh();
        Record(new { phase = "mount", ms = Stopwatch.GetElapsedTime(started).TotalMilliseconds });

        var displayedSource = reference?.Text ?? source;
        Require(displayedSource == source || (reference is not null && displayedSource == source.Replace("\r\n", "\n")),
            "The native control changed the opening source beyond its line ending projection.");
        (long Start, long Length) Selection() =>
            editor?.SourceSelection ?? (field.SelectionStart, field.SelectionLength);
        int SourceBoundary(int offset) => offset > 0 && offset < displayedSource.Length &&
            (char.IsLowSurrogate(displayedSource[offset]) ||
             (displayedSource[offset - 1] == '\r' && displayedSource[offset] == '\n'))
                ? offset - 1 : offset;
        var maxNativeUnits = field.TextLength;
        void Seek(int offset)
        {
            if (editor is not null)
            {
                Require(editor.RevealSourceOffset(offset), $"Could not reveal source offset {offset}.");
            }
            else
            {
                field.Select(offset, 0);
                field.ScrollToCaret();
            }
        }
        void Measure(string phase, int sample, Action action)
        {
            Record(new { phase, sample });
            var start = Stopwatch.GetTimestamp();
            action();
            Application.DoEvents();
            surface.Refresh();
            Record(new { phase, sample, ms = Stopwatch.GetElapsedTime(start).TotalMilliseconds });
            maxNativeUnits = Math.Max(maxNativeUnits, field.TextLength);
        }

        const int samples = 24;
        for (var sample = 1; sample <= samples; sample++)
        {
            var offset = SourceBoundary(displayedSource.Length / samples * sample);
            Measure("seek", sample, () => Seek(offset));
            Require(Selection() == (offset, 0), $"Seek {sample} lost the source caret.");
            Measure("insert", sample, () => SendKeys.SendWait("x"));
            Require(Selection() == (offset + 1, 0), $"Insert {sample} missed the source caret.");
            Record(new { phase = "restore", sample });
            SendKeys.SendWait("{BACKSPACE}");
            Application.DoEvents();
            Require(Selection() == (offset, 0), $"Backspace {sample} missed the inserted text.");
        }

        const int firstVisibleLine = 0x00ce, scrollLines = 0x00b6, horizontalScroll = 0x0114;
        var horizontal = workload == "unicode";
        Seek(horizontal ? 0 : SourceBoundary(displayedSource.Length / 2));
        Application.DoEvents();
        var scrollbar = editor?.Controls.OfType<VScrollBar>().Single();
        var baseLine = scrollbar?.Value ?? 0;
        long Origin() => horizontal ? field.GetPositionFromCharIndex(0).X :
            scrollbar?.Value ?? (long)SendMessage(field.Handle, firstVisibleLine, 0, 0);
        var selection = Selection();
        for (var sample = 1; sample <= samples; sample++)
        {
            var direction = sample % 2 == 1 ? 1 : -1;
            var origin = Origin();
            Measure(horizontal ? "pan-horizontal" : "pan-vertical", sample, () =>
            {
                if (horizontal) SendMessage(field.Handle, horizontalScroll, direction > 0 ? 1 : 0, 0);
                else if (editor is not null) editor.ScrollToSourceLine(baseLine + (direction > 0 ? 8 : 0));
                else SendMessage(field.Handle, scrollLines, 0, direction * 8);
            });
            Require(Origin() != origin && Selection() == selection, $"Pan {sample} failed to move or changed selection.");
        }

        int[] widths = [320, 480, 720, 560];
        for (var sample = 1; sample <= samples; sample++)
        {
            var size = new Size(widths[(sample - 1) % widths.Length], 240);
            Measure("resize", sample, () => form.ClientSize = size);
            Require(surface.Size == size && Selection() == selection, $"Resize {sample} changed the target size or selection.");
        }

        using var process = Process.GetCurrentProcess();
        Record(new { peakWorkingSetBytes = process.PeakWorkingSet64, maxNativeUnits });
        Record(new { phase = "verify source" });
        if (editor is not null)
        {
            Require(maxNativeUnits <= 32_768, "The Rust editor exceeded its native window limit.");
            editor.SelectAllSource();
            SendMessage(field.Handle, 0x0301, 0, 0);
            Require(encoding.GetBytes(Clipboard.GetText(TextDataFormat.UnicodeText)).AsSpan().SequenceEqual(bytes),
                "The Rust editor did not recover the original source bytes.");
        }
        else Require(field.Text == displayedSource, "The stock editor changed the opening text projection.");
        Seek(0);
        Application.DoEvents();
        SaveViewport(surface, field, Path.Combine(output, "viewport.png"));
        Record(new { result = "verified", exactUtf8 = editor is not null || displayedSource == source });
    }

    private static Form Mount(Control surface, RichTextBox field)
    {
        var form = new Form { ClientSize = new Size(560, 240), StartPosition = FormStartPosition.CenterScreen };
        surface.Dock = DockStyle.Fill;
        form.Controls.Add(surface);
        form.Show();
        form.Activate();
        field.Focus();
        Application.DoEvents();
        Require(field.Focused, "The Windows comparison fixture requires an interactive foreground desktop.");
        return form;
    }

    private static RichTextBox Input(HickoryEditor editor) => editor.Controls.OfType<RichTextBox>().Single();

    private static void SaveViewport(Control surface, Control field, string path)
    {
        var hidden = HideCaret(field.Handle);
        try
        {
            surface.Refresh();
            using var bitmap = new Bitmap(surface.Width, surface.Height);
            using (var graphics = Graphics.FromImage(bitmap))
                graphics.CopyFromScreen(surface.PointToScreen(Point.Empty), Point.Empty, surface.Size);
            bitmap.Save(path, ImageFormat.Png);
        }
        finally { if (hidden) ShowCaret(field.Handle); }
    }

    private static void Require(bool condition, string message)
    {
        if (!condition) throw new InvalidOperationException(message);
    }

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool HideCaret(nint window);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool ShowCaret(nint window);
}
