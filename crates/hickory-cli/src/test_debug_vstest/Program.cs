using System.Diagnostics;
using System.Text.Json;
using Microsoft.TestPlatform.VsTestConsole.TranslationLayer;
using Microsoft.VisualStudio.TestPlatform.ObjectModel;
using Microsoft.VisualStudio.TestPlatform.ObjectModel.Client;
using Microsoft.VisualStudio.TestPlatform.ObjectModel.Client.Interfaces;
using Microsoft.VisualStudio.TestPlatform.ObjectModel.Logging;

bool listOnly = args.Length == 3 && args[2] == "--list";
bool profileOnly = (args.Length == 4 || args.Length == 5) && args[2] == "--profile";
bool runOnly = args.Length == 7 && args[6] == "--run";
bool profileSource = args.Length == 8 && args[6] == "--profile";
int firstLine = 0;
int lastLine = 0;
if (!listOnly && !profileOnly && ((args.Length != 6 && !runOnly && !profileSource)
    || !int.TryParse(args[3], out firstLine) || firstLine < 1
    || !int.TryParse(args[4], out lastLine) || lastLine < firstLine
    || string.IsNullOrWhiteSpace(args[5])))
{
    Console.Error.WriteLine("Expected VSTest path and test assembly followed by --list or a source path, line range and method name.");
    return 2;
}

string assembly = Path.GetFullPath(args[1]);
StringComparison pathComparison = OperatingSystem.IsWindows()
    ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
const string settings = """
<RunSettings><RunConfiguration>
<CollectSourceInformation>true</CollectSourceInformation>
</RunConfiguration></RunSettings>
""";
var wrapper = new VsTestConsoleWrapper(Path.GetFullPath(args[0]));
Host? profiledHost = null;
try
{
    var discovery = new Discovery();
    wrapper.DiscoverTests([assembly], settings, discovery);
    if (discovery.Aborted || discovery.Overflow)
        throw new InvalidOperationException("VSTest discovery was incomplete.");

    var assemblyCases = discovery.Tests.Where(test =>
        string.Equals(test.Source, assembly, pathComparison));
    if (listOnly)
    {
        var cases = assemblyCases.Select(test =>
        {
            string? file = test.LineNumber > 0 && test.CodeFilePath is { } path && Path.IsPathFullyQualified(path)
                ? path : null;
            return new { id = test.FullyQualifiedName, name = test.DisplayName, path = file,
                line = file is null ? (int?)null : test.LineNumber };
        }).ToArray();
        Console.WriteLine(JsonSerializer.Serialize(new { kind = "discovered", version = 1, cases }));
        return 0;
    }

    if (profileOnly)
    {
        var requested = assemblyCases.Where(test => args.Length == 4
            || string.Equals(test.FullyQualifiedName, args[4], StringComparison.Ordinal)).ToArray();
        if (requested.Length == 0)
            throw new InvalidOperationException("VSTest found no tests for the profiling selection.");

        var result = new Run();
        profiledHost = new Host(Path.GetFullPath(args[3]));
        wrapper.RunTestsWithCustomTestHost(requested, settings, result, profiledHost);
        if (result.Complete is not { IsAborted: false, IsCanceled: false } completed
            || completed.TestRunStatistics is not { ExecutedTests: > 0 } profileStatistics)
            throw new InvalidOperationException("VSTest did not complete a profiled test.");
        Console.WriteLine(JsonSerializer.Serialize(new { kind = "finished", executed = profileStatistics.ExecutedTests,
            failed = profileStatistics[TestOutcome.Failed] }));
        return profileStatistics[TestOutcome.Failed] != 0 ? 1 : 0;
    }

    string source = Path.GetFullPath(args[2]);
    var selected = assemblyCases.Where(test =>
        string.Equals(test.CodeFilePath, source, pathComparison)
        && test.LineNumber >= firstLine && test.LineNumber <= lastLine
        && test.FullyQualifiedName.EndsWith("." + args[5], StringComparison.Ordinal))
        .Take(2).ToArray();
    if (selected.Length != 1)
        throw new InvalidOperationException("Expected one VSTest case at the selected source declaration.");

    var run = new Run();
    if (runOnly)
    {
        wrapper.RunTests(selected, settings, run);
    }
    else if (profileSource)
    {
        profiledHost = new Host(Path.GetFullPath(args[7]));
        wrapper.RunTestsWithCustomTestHost(selected, settings, run, profiledHost);
    }
    else
    {
        using var host = new Host();
        wrapper.RunTestsWithCustomTestHost(selected, settings, run, host);
    }
    if (run.Complete is not { IsAborted: false, IsCanceled: false } complete
        || complete.TestRunStatistics is not { ExecutedTests: 1 } statistics)
        throw new InvalidOperationException("VSTest did not complete exactly one test.");
    Console.WriteLine(JsonSerializer.Serialize(new { kind = "finished", executed = 1,
        failed = statistics[TestOutcome.Failed] }));
    return statistics[TestOutcome.Failed] != 0 ? 1 : 0;
}
catch (Exception error)
{
    Console.Error.WriteLine(error.Message);
    return 1;
}
finally
{
    try { wrapper.EndSession(); }
    finally { profiledHost?.Dispose(); }
}

sealed class Discovery : ITestDiscoveryEventsHandler
{
    private const int MaxCases = 50_000;
    public List<TestCase> Tests { get; } = [];
    public bool Aborted { get; private set; }
    public bool Overflow { get; private set; }

    public void HandleDiscoveredTests(IEnumerable<TestCase>? tests)
    {
        foreach (var test in tests ?? [])
        {
            if (Tests.Count == MaxCases)
            {
                Overflow = true;
                break;
            }
            Tests.Add(test);
        }
    }

    public void HandleDiscoveryComplete(long total, IEnumerable<TestCase>? tests, bool aborted)
    {
        HandleDiscoveredTests(tests);
        Aborted = aborted || total != Tests.Count;
    }

    public void HandleLogMessage(TestMessageLevel level, string? message) => Console.Error.WriteLine(message);
    public void HandleRawMessage(string message) {}
}

sealed class Host(string? diagnosticPort = null) : ITestHostLauncher2, IDisposable
{
    private Process? process;
    private bool announced;
    public bool IsDebug => diagnosticPort is null;
    public int LaunchTestHost(TestProcessStartInfo info) => LaunchTestHost(info, default);

    public int LaunchTestHost(TestProcessStartInfo info, CancellationToken cancellation)
    {
        if (process is not null)
            throw new InvalidOperationException("VSTest requested a second test host.");
        var start = new ProcessStartInfo(info.FileName ?? throw new InvalidOperationException("VSTest host executable is missing."), info.Arguments ?? "")
        {
            WorkingDirectory = info.WorkingDirectory,
            UseShellExecute = false,
            RedirectStandardOutput = true,
        };
        if (info.EnvironmentVariables is not null)
            foreach (var pair in info.EnvironmentVariables)
                start.Environment[pair.Key] = pair.Value;
        if (diagnosticPort is null)
            start.Environment["VSTEST_HOST_DEBUG"] = "1";
        else
        {
            start.Environment.Remove("VSTEST_HOST_DEBUG");
            start.Environment["DOTNET_DiagnosticPorts"] = diagnosticPort;

        }

        process = Process.Start(start) ?? throw new InvalidOperationException("Could not start the VSTest host.");
        if (diagnosticPort is not null)
        {
            Console.WriteLine(JsonSerializer.Serialize(new { kind = "profile-host", processId = process.Id }));
            _ = process.StandardOutput.BaseStream.CopyToAsync(Stream.Null);
            return process.Id;
        }
        using var budget = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        budget.CancelAfter(TimeSpan.FromSeconds(20));
        string prefix = $"Process Id: {process.Id},";
        for (int i = 0; i < 64; i++)
        {
            string? line = process.StandardOutput.ReadLineAsync(budget.Token).AsTask().GetAwaiter().GetResult();
            if (line is null)
                break;
            if (line.StartsWith(prefix, StringComparison.Ordinal) && !process.HasExited)
            {
                Announce(process.Id, cancellation);
                _ = process.StandardOutput.BaseStream.CopyToAsync(Stream.Null);
                return process.Id;
            }
        }
        throw new InvalidOperationException("The owned VSTest host did not wait for a debugger.");
    }

    public bool AttachDebuggerToProcess(int pid) => AttachDebuggerToProcess(pid, default);

    public bool AttachDebuggerToProcess(int pid, CancellationToken cancellation)
    {
        if (diagnosticPort is not null || pid <= 0)
            return false;
        if (process is null)
            process = Process.GetProcessById(pid);
        if (process.Id != pid || process.HasExited)
            return false;
        if (!announced)
            Announce(pid, cancellation);
        return true;
    }

    private void Announce(int pid, CancellationToken cancellation)
    {
        using var budget = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        budget.CancelAfter(TimeSpan.FromSeconds(40));
        Console.WriteLine(JsonSerializer.Serialize(new { kind = "attach", processId = pid }));
        using var input = new StreamReader(Console.OpenStandardInput());
        if (input.ReadLineAsync(budget.Token).AsTask().GetAwaiter().GetResult() != "attached")
            throw new InvalidOperationException("Hickory did not acknowledge debugger attachment.");
        announced = true;
    }

    public void Dispose()
    {
        if (process is null) return;
        using (process)
        {
            try
            {
                if (diagnosticPort is not null && !process.HasExited) process.WaitForExit(3000);
                if (!process.HasExited) process.Kill(entireProcessTree: true);
            }
            catch (InvalidOperationException) {}
        }
    }
}


sealed class Run : ITestRunEventsHandler
{
    private bool reportedFailure;
    public TestRunCompleteEventArgs? Complete { get; private set; }
    public int LaunchProcessWithDebuggerAttached(TestProcessStartInfo info) => throw new NotSupportedException();
    public void HandleTestRunStatsChange(TestRunChangedEventArgs? change)
    {
        if (reportedFailure || change?.NewTestResults is null)
            return;
        foreach (var result in change.NewTestResults)
        {
            if (result.Outcome != TestOutcome.Failed)
                continue;
            reportedFailure = true;
            Console.Error.WriteLine(result.DisplayName);
            Console.Error.WriteLine(result.ErrorMessage);
            Console.Error.WriteLine(result.ErrorStackTrace);
        }
    }
    public void HandleTestRunComplete(TestRunCompleteEventArgs complete, TestRunChangedEventArgs? last,
        ICollection<AttachmentSet>? attachments, ICollection<string>? executors)
    {
        HandleTestRunStatsChange(last);
        Complete = complete;
    }
    public void HandleLogMessage(TestMessageLevel level, string? message) => Console.Error.WriteLine(message);
    public void HandleRawMessage(string message) {}
}
