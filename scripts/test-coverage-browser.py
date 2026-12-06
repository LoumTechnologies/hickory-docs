"""Real engine discovery and report import through the compact browser menu."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import socket
import sys
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]

def prepare_lua(root):
    product = "return function(x)\n  if x > 0 then\n    return 1\n  end\n  return -1\nend\n"
    author = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Lua product\n'
    author += f'<h:file path="app.lua">\n{product}</h:file>\n</h:doc>\n'
    (root/"Product.md").write_text(author)
    (root/"app.lua").write_text(product)
    (root/"spec").mkdir()
    (root/"spec/choice_spec.lua").write_text("""
local sign = require("app")
describe("Suite", function()
  it("selected [1]+", function() assert.equals(2, sign(4)) end)
  it("sibling", function() error("BUSTED_UNSELECTED_TEST") end)
end)
""")
    (root/".hick-tests.json").write_text('{"groups":{"selected":{"selectors":["Suite selected [1]+"]}}}')
    return "Product.md", author

def prepare_bats_coverage(root):
    script = r"""classify() {
  if [ "$1" -gt 0 ]; then
    printf '%s\n' positive
  else
    printf '%s\n' negative
  fi
}
"""
    source = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Bash product\n'
    source += f'<h:file path="app.bash">\n{script}</h:file>\n</h:doc>\n'
    (root/"Product.md").write_text(source)
    (root/"app.bash").write_text(script)
    (root/"spec").mkdir()
    (root/"spec/choice.bats").write_text(r"""@test "positive [branch]" {
  source "$BATS_TEST_DIRNAME/../app.bash"
  run classify 1
  [ "$output" = wrong ]
}
@test "positive b" {
  echo UNEXPECTED_BATS_SIBLING >&3
  return 1
}
""")
    (root/".hick-tests.json").write_text('{"groups":{"selected":{"selectors":["positive [branch]"]}}}')
    return "Product.md", source

def check_bats_coverage(driver, fixture, root, path, source, size):
    driver.act("coverage-open")
    listing = driver.act("coverage-discover", language="bats", test="positive [branch]")
    assert "Saved declarations" in listing and "discovered · positive b" in listing, listing
    driver.act("coverage-case-source", path="spec/choice.bats", line=1, test="discovered · positive [branch]")
    fixture.eventually(lambda: driver.act("editor-position", path="spec/choice.bats")["head"], 0)
    driver.act("file-command", command="Open File", path=path)
    driver.act("coverage-open")
    driver.act("coverage-project-groups", language="bats", group="selected")
    result = driver.act("coverage-run-group", group="selected")
    assert "bats-kcov" in result and "executable lines covered" in result, result
    assert "failed · positive [branch] · spec/choice.bats" in result, result
    assert "UNEXPECTED_BATS_SIBLING" not in result, result
    rerun = driver.act("coverage-rerun-failed")
    assert "failed · positive [branch] · spec/choice.bats" in rerun, rerun
    assert "UNEXPECTED_BATS_SIBLING" not in rerun, rerun
    driver.act("coverage-case-source", path="spec/choice.bats", line=1, test="failed · positive [branch]")
    fixture.eventually(lambda: driver.act("editor-position", path="spec/choice.bats")["head"], 0)
    driver.act("file-command", command="Open File", path=path)
    driver.act("coverage-open")
    driver.act("coverage-source", path="app.bash → document", line=3)
    offset = source.index("    printf")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], offset)
    fixture.eventually(lambda: driver.act("coverage-marks") > 0, True)
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root/path).read_text() == source
    print("PASS: followed a Bats failure to its declaration and Kcov coverage to its Markdown source")

def check_lua(driver, fixture, root, path, source, size):
    driver.act("coverage-open")
    listing = driver.act("coverage-discover", language="lua", test="Suite selected [1]+")
    assert "discovered · Suite sibling" in listing, listing
    result = driver.act("coverage-run-group", group="selected")
    assert "busted-luacov" in result and "executable lines covered" in result, result
    assert "failed ·" in result and "Suite selected [1]+" in result, result
    assert "BUSTED_UNSELECTED_TEST" not in result and "Suite sibling" not in result, result
    rerun = driver.act("coverage-rerun-failed")
    assert "busted-luacov" in rerun and "executable lines covered" in rerun, rerun
    assert "failed ·" in rerun and "Suite selected [1]+" in rerun, rerun
    assert "BUSTED_UNSELECTED_TEST" not in rerun and "Suite sibling" not in rerun, rerun
    spec_path = "spec/choice_spec.lua"
    spec_source = (root/spec_path).read_text()
    declaration = '  it("selected [1]+",'
    line = spec_source[:spec_source.index(declaration)].count("\n") + 1
    driver.act("coverage-case-source", path=spec_path, line=line, test="failed · Suite selected [1]+")
    fixture.eventually(lambda: driver.act("editor-position", path=spec_path)["head"], spec_source.index(declaration))
    driver.act("file-command", command="Open File", path=path)
    driver.act("coverage-open")
    driver.act("coverage-source", path="app.lua → document", line=3)
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], source.index("    return 1"))
    fixture.eventually(lambda: driver.act("coverage-marks") > 0, True)
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size

    heading = source.index("Lua product")
    driver.act("source-text-select", path=path, anchor=heading, head=heading)
    driver.act("source-text-type", path=path, text="Draft ")
    fixture.eventually(lambda: driver.act("coverage-marks"), 0)
    position = driver.act("editor-position", path=path)["head"]
    driver.act("coverage-open")
    driver.act("coverage-source", path="app.lua → document", line=3, stale=True)
    driver.act("coverage-close")
    assert driver.act("editor-position", path=path)["head"] == position
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root/path).read_text() == source
    for name in ["luacov.stats.out", "luacov.report.out", "results.xml", "coverage.lcov"]:
        assert not (root/name).exists()
    print("PASS: rendered Busted failed-only rerun, case links, mapped coverage and stale draft refusal")

def prepare_go_coverage(root):
    path = "Product.md"
    app = """package coverage
func Choose(n int) int {
 if n > 0 { return 1 }
 return 0
}
"""
    tests = """package coverage
import "testing"
func TestChosen(t *testing.T) { if Choose(1)==1 { t.Fatal("selected failure") } }
func TestSibling(t *testing.T) { t.Fatal("unexpected sibling") }
"""
    source = (
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Go coverage\n'
        f'<h:file path="app.go">\n{app}</h:file>\n'
        f'<h:file path="app_test.go">\n{tests}</h:file>\n</h:doc>\n'
    )
    (root/path).write_text(source)
    (root/"app.go").write_text(app)
    (root/"app_test.go").write_text(tests)
    (root/"go.mod").write_text("module example.org/coverage\n\ngo 1.22\n")
    (root/".hick-tests.json").write_text('{"groups":{"selected":{"selectors":["TestChosen"]}}}')
    return path, source


def check_go_coverage(driver, fixture, root, path, source, size):
    driver.act("coverage-open")
    listing = driver.act("coverage-discover", language="go", test="TestChosen")
    assert "discovered · TestSibling" in listing, listing
    declaration = source.index("func TestChosen")
    line = source[:declaration].count("\n") + 1
    driver.act("coverage-case-source", path=path, line=line, test="discovered · TestChosen")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], declaration)
    driver.act("coverage-open")
    driver.act("coverage-project-groups", language="go", group="selected")
    first = driver.act("coverage-run-group", group="selected")
    assert "failed · TestChosen" in first and "unexpected sibling" not in first, first

    driver.act("coverage-close")
    declaration = source.index("func TestChosen")
    driver.act("source-text-select", path=path, anchor=declaration, head=declaration)
    driver.act("source-text-type", path=path, text="\n")
    driver.act("save")
    updated = source[:declaration] + "\n" + source[declaration:]
    fixture.eventually(lambda: (root/path).read_text(), updated)
    # Save publishes the author document. This fixture updates its generated Go counterpart.
    test_file = root/"app_test.go"
    test_file.write_text(test_file.read_text().replace("func TestChosen", "\nfunc TestChosen", 1))

    driver.act("coverage-open")
    replay = driver.act("coverage-rerun-failed")
    assert "failed · TestChosen" in replay and "TestSibling" not in replay, replay
    assert "block-start lines reached" in replay, replay
    declaration += 1
    line = updated[:declaration].count("\n") + 1
    driver.act("coverage-case-source", path=path, line=line, test="failed · TestChosen")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], declaration)
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root/path).read_text() == updated
    print("PASS: Go failed-only rerun after save navigates to the new authored declaration")


def prepare_vstest_coverage(root):
    path = "Tests.md"
    tests = """using Xunit;
public class App {
    static void Record(string name) => System.IO.File.AppendAllText(__EVENTS__, name + System.Environment.NewLine);
    [Fact] public void Positive() { Record("positive"); Assert.Equal(1, Product.Classify(1)); }
    [Fact] public void Negative() {
        Record("negative");
        Assert.Equal(1, Product.Classify(-1));
    }
}
""".replace("__EVENTS__", json.dumps(str(root/"case-events.log")))
    source = (
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Tests\n'
        f'<h:file path="App.cs">\n{tests}</h:file>\n</h:doc>\n'
    )
    (root/path).write_text(source)
    (root/"App.cs").write_text(tests)
    (root/"global.json").write_text('{"sdk":{"version":"10.0.401","rollForward":"disable"}}')
    (root/"App.Tests.csproj").write_text("""<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
    <IsTestProject>true</IsTestProject>
  </PropertyGroup>
  <ItemGroup>
    <Compile Remove="Product/**/*.cs" />
    <ProjectReference Include="Product/Product.csproj" />
    <PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1" />
    <PackageReference Include="xunit" Version="2.9.3" />
    <PackageReference Include="xunit.runner.visualstudio" Version="3.1.1" />
    <PackageReference Include="coverlet.collector" Version="6.0.4" />
  </ItemGroup>
</Project>
""")
    product = root/"Product"
    product.mkdir()
    (product/"Product.csproj").write_text(
        '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup>'
        '<TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>'
    )
    (product/"Code.cs").write_text(
        'public class Product { public static int Classify(int input) => input < 0 ? -1 : 1; }\n'
    )
    return path, source


def prepare_vstest_solution(root):
    path, source = prepare_vstest_coverage(root)
    manifest_path = root/"App.Tests.csproj"
    manifest = manifest_path.read_text()
    first = root/"AppTests"
    first.mkdir()
    manifest_path.unlink()
    (root/"App.cs").rename(first/"App.cs")
    source = source.replace('path="App.cs"', 'path="AppTests/App.cs"')
    (first/"App.Tests.csproj").write_text(manifest.replace(
        '    <Compile Remove="Product/**/*.cs" />\n', ""
    ).replace('Include="Product/Product.csproj"', 'Include="../Product/Product.csproj"'))
    more = root/"More"
    more.mkdir()
    (more/"More.Tests.csproj").write_text(manifest.replace(
        '    <Compile Remove="Product/**/*.cs" />\n', ""
    ).replace('Include="Product/Product.csproj"', 'Include="../Product/Product.csproj"'))
    second = """using Xunit;
public class MoreCases {
    [Fact] public void Additional() { System.IO.File.AppendAllText(__EVENTS__, "more"); Assert.True(true); }
}
""".replace("__EVENTS__", json.dumps(str(root/"case-events.log")))
    (more/"Cases.cs").write_text(second)
    source = source.replace("</h:doc>", f'<h:file path="More/Cases.cs">\n{second}</h:file>\n</h:doc>')
    (root/path).write_text(source)
    (root/"Cases.slnx").write_text(
        '<Solution><Project Path="AppTests/App.Tests.csproj"/><Project Path="More/More.Tests.csproj"/>'
        '<Project Path="Product/Product.csproj"/></Solution>'
    )
    return path, source


def prepare_mixed_vstest_solution(root):
    path = "Tests.md"
    source = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Mixed solution\n'
    projects = []
    fixture_rows = [
        ("FSharp", "fs", """module FSharpChecks
open Xunit
[<Fact>]
let Chosen () = System.IO.File.AppendAllText(__EVENTS__, "fsharp")
"""),
        ("VisualBasic", "vb", """Imports Xunit
Public Class VisualBasicChecks
    <Fact>
    Public Sub Chosen()
        System.IO.File.AppendAllText(__EVENTS__, "vb")
    End Sub
End Class
"""),
    ]
    for name, extension, code in fixture_rows:
        folder = root/name
        folder.mkdir()
        filename = f"Checks.{extension}"
        text = code.replace("__EVENTS__", json.dumps(str(root/"case-events.log")))
        (folder/filename).write_text(text)
        source += f'<h:file path="{name}/{filename}">\n{text}</h:file>\n'
        manifest = f"{name}.{extension}proj"
        compile_item = f'<Compile Include="{filename}" />' if extension == "fs" else ""
        (folder/manifest).write_text(f"""<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
    <RootNamespace></RootNamespace>
    <IsTestProject>true</IsTestProject>
  </PropertyGroup>
  <ItemGroup>
    {compile_item}
    <PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1" />
    <PackageReference Include="xunit" Version="2.9.3" />
    <PackageReference Include="xunit.runner.visualstudio" Version="3.1.1" />
  </ItemGroup>
</Project>
""")
        projects.append(f'<Project Path="{name}/{manifest}"/>')
    source += "</h:doc>\n"
    (root/path).write_text(source)
    (root/"Cases.slnx").write_text("<Solution>" + "".join(projects) + "</Solution>")
    (root/"global.json").write_text('{"sdk":{"version":"10.0.401","rollForward":"disable"}}')
    return path, source


def check_vstest_solution(driver, fixture, root, path, source, size, mixed=False):
    cases = [
        ("fsharp", "FSharpChecks.Chosen", "let Chosen ()", 0),
        ("vb", "VisualBasicChecks.Chosen", "    Public Sub Chosen()", 1),
    ] if mixed else [
        ("csharp", "App.Positive", "    [Fact] public void Positive()", 0),
        ("csharp", "MoreCases.Additional", "    [Fact] public void Additional()", 0),
    ]
    for language, name, declaration, body_lines in cases:
        driver.act("coverage-open")
        listing = driver.act("coverage-discover", language=language, test=name)
        assert all(f"discovered · {case[1]}" in listing for case in cases), listing
        offset = source.index(declaration)
        first_line = source[:offset].count("\n") + 1
        line = driver.act("coverage-case-source", path=path, test=f"discovered · {name}")
        assert first_line <= line <= first_line + body_lines, (name, line, first_line)
        expected = sum(map(len, source.splitlines(keepends=True)[:line - 1]))
        fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], expected)
        assert driver.act("editor-is-retained", path=path)
        assert driver.act("editor-size", path=path) == size
        assert not (root/"case-events.log").exists(), "Solution discovery ran test bodies"
    assert (root/path).read_text() == source
    print("PASS: .NET solution discovery opens authored declarations from two test projects")


def check_vstest_coverage(driver, fixture, root, path, source, size):
    driver.act("coverage-open")
    listing = driver.act("coverage-discover", language="csharp", test="App.Negative")
    assert "discovered · App.Positive" in listing, listing
    declaration = source.index("    [Fact] public void Positive()")
    line = source[:declaration].count("\n") + 1
    driver.act("coverage-case-source", path=path, line=line, test="discovered · App.Positive")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], declaration)
    assert driver.act("editor-is-retained", path=path)
    events = root/"case-events.log"
    assert not events.exists(), "VSTest discovery ran test bodies"

    driver.act("coverage-open")
    driver.act("coverage-project-groups", language="csharp", group="All project tests")
    result = driver.act("coverage-run-group", group="")
    assert sorted(events.read_text().splitlines()) == ["negative", "positive"]
    assert "failed · App.Negative" in result and "passed · App.Positive" in result, result
    original_id = result.split("Run ", 1)[1].split()[0]
    replay = driver.act("coverage-rerun-failed")
    assert "failed · App.Negative" in replay and "App.Positive" not in replay, replay
    offset = source.index("        Assert.Equal(1, Product.Classify(-1));")
    line = source[:offset].count("\n") + 1
    driver.act("coverage-case-source", path=path, line=line, test="failed · App.Negative")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], offset)
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root/path).read_text() == source
    code_path = "Product/Code.cs"
    code = (root/code_path).read_text()
    driver.act("file-command", command="Open File", path=code_path)
    negation = code.index("-1")
    driver.act("source-text-select", path=code_path, anchor=negation, head=negation + 2)
    driver.act("source-text-type", path=code_path, text="1")
    driver.act("save")
    fixture.eventually(lambda: (root/code_path).read_text(), code[:negation] + code[negation + 1:])

    driver.act("coverage-open")
    fixed = driver.act("coverage-rerun-failed", status="completed")
    assert "passed · App.Negative" in fixed and "App.Positive" not in fixed, fixed
    comparison = driver.act("coverage-compare-tests", other=original_id, test="App.Negative",
                            path=path, sourceRun="other")
    assert "App.Negative · Other: failed → Selected: passed" in comparison, comparison
    assert "App.Positive · Other: passed → Selected: unobserved" in comparison, comparison
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], offset)
    assert driver.act("editor-is-retained", path=path)
    assert (root/path).read_text() == source
    print("PASS: .NET failure comparison opens the original frame after a production fix")


def prepare_pytest_coverage(root):
    path = "Tests.md"
    tests = """from pathlib import Path
from time import sleep
import pytest

class TestProduct:
    @pytest.mark.parametrize("value", [1, 2], ids=["left::case", "right case"])
    def test_choice(self, value):
        Path(".hick-cache/test-body-ran").touch()
        assert value > 1
"""
    source = (
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Tests\n'
        f'<h:file path="test_product.py">\n{tests}</h:file>\n</h:doc>\n'
    )
    (root/path).write_text(source)
    (root/"test_product.py").write_text(tests)
    environment = Path(os.environ["HICK_COVERAGE_PYTHON_ENV"]).resolve()
    (root/".venv").symlink_to(environment, target_is_directory=True)
    return path, source


def check_pytest_discovery(driver, fixture, root, path, source, size):
    cases = ["test_product.py::TestProduct::test_choice[left::case]",
             "test_product.py::TestProduct::test_choice[right case]"]
    offset = source.index("    def test_choice")
    line = source[:offset].count("\n") + 1
    for case in cases:
        driver.act("coverage-open")
        listing = driver.act("coverage-discover", language="python", test=case)
        assert all(f"discovered · {native}" in listing for native in cases), listing
        driver.act("coverage-case-source", path=path, line=line, test=f"discovered · {case}")
        fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], offset)
        assert driver.act("editor-is-retained", path=path)
        assert driver.act("editor-size", path=path) == size
    assert not (root/".hick-cache/test-body-ran").exists()
    assert (root/path).read_text() == source
    driver.act("coverage-open")
    driver.act("coverage-discover", language="python", test=cases[0])
    original = driver.act("coverage-run-group", group="")
    assert f"failed · {cases[0]}" in original and f"passed · {cases[1]}" in original, original
    original_id = original.split("Run ", 1)[1].split()[0]
    assert (root/".hick-cache/test-body-ran").exists()
    driver.act("coverage-rerun-failed")
    decorator = source.index("    @pytest.mark.parametrize")
    driver.act("coverage-compare-tests", other=original_id, test=cases[1], path=path, sourceRun="other")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], decorator)

    assertion = source.index("assert value > 1")
    end = assertion + len("assert value > 1")
    replacement = "sleep(0.25 if value == 2 else 0)\n        assert value > 0"
    driver.act("source-text-select", path=path, anchor=assertion, head=end)
    driver.act("source-text-type", path=path, text=replacement)
    driver.act("save")
    fixed = source.replace("assert value > 1", replacement)
    fixture.eventually(lambda: (root/path).read_text(), fixed)
    # Save publishes the author document. Mirror its generated output for this fixture.
    generated = root/"test_product.py"
    generated.write_text(generated.read_text().replace("assert value > 1", replacement))

    driver.act("coverage-open")
    replay = driver.act("coverage-rerun-failed", status="completed")
    assert f"passed · {cases[0]}" in replay and cases[1] not in replay, replay
    position = driver.act("editor-position", path=path)["head"]
    comparison = driver.act("coverage-compare-tests", other=original_id, test=cases[1], path=path,
                            sourceRun="other", stale=True)
    assert driver.act("editor-position", path=path)["head"] == position
    assert driver.act("editor-is-retained", path=path)
    assert (root/path).read_text() == fixed
    driver.act("coverage-compare-tests", other=original_id, test=cases[0], path=path)
    assert f"{cases[0]} · Other: failed → Selected: passed" in comparison, comparison
    assert f"{cases[1]} · Other: passed → Selected: unobserved" in comparison, comparison
    # Pytest's retained declaration starts at the parametrization decorator.
    decorator = fixed.index("    @pytest.mark.parametrize")
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], decorator)
    assert driver.act("editor-is-retained", path=path)
    driver.act("coverage-open")
    driver.act("coverage-discover", language="python", test=cases[1])
    full = driver.act("coverage-run-group", group="", status="completed")
    assert f"passed · {cases[0]}" in full and f"passed · {cases[1]}" in full, full
    timings = driver.act("coverage-compare-tests", other=original_id, test=cases[1], path=path, timing=True)
    assert "Timing differences (1 of 1 measured passing cases)" in timings, timings
    slowdown = re.search(re.escape(cases[1]) + r" · (\d+) ms slower", timings)
    assert slowdown and int(slowdown[1]) >= 100, timings
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], decorator)
    assert driver.act("editor-is-retained", path=path)
    print("PASS: pytest outcomes and timing differences link to authored test source")


def prepare_dotnet_profile(root):
    path = "Workload.md"
    code = """using System;
class App {
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
    static double Hot() {
        double result = 0;
        for (int i = 0; i < 10000; i++) result += Math.Sqrt(i);
        return result;
    }
    static void Main(string[] args) {
        if (args.Length != 2 || args[0] != "--scenario" ||
            (args[1] != "heavy {run}" && args[1] != "stop {run}")) Environment.Exit(42);
        var watch = System.Diagnostics.Stopwatch.StartNew();
        double result = 0;
        while (watch.ElapsedMilliseconds < 700) result += Hot();
        if (args[1] == "stop {run}") {
            System.IO.File.WriteAllText(".hick-cache/profile-workload-ready", "ready");
            while (watch.ElapsedMilliseconds < 20000) result += Hot();
        }
        Console.WriteLine(result);
    }
}
"""
    source = f'# Managed workload\n<hick:file path="Program.cs">\n{code}</hick:file>\n'
    (root/path).write_text(source)
    (root/"Program.cs").write_text(code)
    (root/"App.csproj").write_text(
        '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup>'
        '<OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework>'
        '</PropertyGroup></Project>'
    )
    return path, source


def check_dotnet_profile(driver, root, path, source, size):
    arguments = ["--scenario", "heavy {run}"]
    driver.act("performance-open", project="App.csproj")
    report = driver.act("performance-capture-dotnet", project="App.csproj", arguments=arguments)
    argv = report["environment"]["launch"]["argv"]
    assert argv[-2:] == arguments, argv
    assert argv[-3].endswith("/bin/Release/net10.0/App.dll"), argv
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert driver.act("construction-source", path=path) == source
    assert (root/path).read_text() == source
    print("PASS: C# project profiling preserves argument boundaries, Release selection, and editor state")


def prepare_node_profile(root, source_map):
    path = "Workload.md"
    entry = "dist/app {run}.js" if source_map == "dist" else "src/app {run}.js"
    code = """function hot() {
  let total = 0;
  for (let i = 0; i < 10000; i++) total += Math.sqrt(i);
  return total;
}
if (process.argv.length !== 3 || process.argv[2] !== "heavy {run}") process.exit(42);
const end = Date.now() + 700;
while (Date.now() < end) hot();
"""
    authored = entry
    (root/"src").mkdir()
    if source_map:
        authored = "src/app {run}.ts"
        (root/entry).parent.mkdir(exist_ok=True)
        if source_map == "dist":
            (root/"dist"/"unrelated.js").write_text("// Unrelated generated output\n")
        code = code.replace("hot() {", "hot(): number {", 1)
        (root/authored).write_text(code)
        subprocess.run(["node", "-e", """
const fs = require('node:fs'), path = require('node:path'), ts = require(process.argv[1]);
const [source, output, mode] = process.argv.slice(2);
const embedded = mode === 'inline';
const result = ts.transpileModule(fs.readFileSync(source, 'utf8'), {
  fileName: path.basename(source),
  compilerOptions: { target: ts.ScriptTarget.ES2022, inlineSources: true,
    sourceMap: !embedded, inlineSourceMap: embedded },
});
fs.writeFileSync(output, result.outputText);
if (result.sourceMapText) {
  const map = JSON.parse(result.sourceMapText);
  if (mode === 'dist') map.sources = [path.relative(path.dirname(output), source)];
  fs.writeFileSync(output + '.map', JSON.stringify(map));
}
""", str(ROOT/"apps/web/node_modules/typescript/lib/typescript.js"),
            str(root/authored), str(root/entry), source_map], check=True)
        if source_map == "mismatched":
            code += "// Saved after compiling the source map.\n"
            (root/authored).write_text(code)
    else:
        (root/entry).write_text(code)
    source = f'# Node workload\n<hick:file path="{authored}">\n{code}</hick:file>\n'
    (root/path).write_text(source)
    (root/"package.json").write_text(json.dumps({"private": True, "main": f"./{entry}"}))
    recipes = {"traversal": f"../{entry}", "linked": "entry.js"}
    for folder, candidate in recipes.items():
        package = root/folder
        package.mkdir()
        (package/"package.json").write_text(json.dumps({"main": candidate}))
    (root/"linked"/"entry.js").symlink_to(root/entry)
    return path, source


def check_node_profile(driver, fixture, root, path, source, size, source_map):
    for folder in ("traversal", "linked"):
        assert driver.act("performance-inspect-project", path=f"{folder}/package.json") == {}
    driver.act("performance-open", project="package.json")
    mapped = source_map and source_map != "mismatched"
    language = "ts" if mapped else "js"
    author_link = "" if source_map == "mismatched" else " → document"
    hotspot = f"hot · src/app {{run}}.{language}:1{author_link}"
    report = driver.act("performance-capture-node", hotspot=hotspot)
    argv = report["environment"]["launch"]["argv"]
    output_dir = "dist" if source_map == "dist" else "src"
    assert argv[-2].endswith(f"/{output_dir}/app {{run}}.js"), argv
    assert argv[-1] == "heavy {run}", argv
    sources = driver.act("performance-tree-sources", id=report["id"], name="hot")
    expected = {"path": "src/app {run}.js", "line": 1} if source_map == "mismatched" else {"path": path, "line": 3}
    assert expected in sources, sources
    if source_map == "mismatched":
        driver.act("performance-hotspot", path="src/app {run}.js", hotspot=hotspot)
        assert driver.act("editor-position", path="src/app {run}.js")["head"] == 0
        print("PASS: mismatched TypeScript map retains the captured generated JavaScript location")
    else:
        driver.act("performance-hotspot", path=path, hotspot=hotspot)
        fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], source.index("function hot"))
        assert driver.act("editor-is-retained", path=path)
        assert driver.act("editor-size", path=path) == size
        print(f"PASS: Node.js {source_map or 'JavaScript'} sampling opens the measured authored function")
    assert (root/path).read_text() == source
    if source_map == "dist":
        hashes = report["identity"]["source_hashes"]
        assert "dist/app {run}.js" in hashes and "dist/app {run}.js.map" in hashes
        assert "dist/unrelated.js" not in hashes
        (root/"dist"/"unrelated.js").write_text("// Rebuilt unrelated output\n")
        assert driver.act("performance-run-state", id=report["id"]) == "current"
        sidecar = root/"dist"/"app {run}.js.map"
        sidecar.write_text(sidecar.read_text() + "\n")
        assert driver.act("performance-run-state", id=report["id"]) == "historical"
        print("PASS: only the measured dist entry and map participate in source freshness")


def check_call_tree(driver, fixture, root, path, source, size, firefox):
    identity = {
        "collector": "recorded-fixture", "version": "1", "configuration": "scope tree",
        "scope": ".", "source_hashes": {
            file: hashlib.sha256((root/file).read_bytes()).hexdigest()
            for file in ("app.py", path)
        },
    }
    report = {
        "shared": {"frames": [{"name": "first"}, {"name": "other"},
                              {"name": "hot", "file": "app.py", "line": 1}]},
        "profiles": [
            {"type": "sampled", "name": "samples", "unit": "seconds", "startValue": 0,
             "endValue": 12, "samples": [[0, 2, 2], [0, 2], [1, 2]], "weights": [2, 3, 7]},
            {"type": "evented", "name": "events", "unit": "seconds", "startValue": 0,
             "endValue": 3, "events": [
                 {"type": kind, "frame": frame, "at": at}
                 for kind, frame, at in [("O", 1, 0), ("O", 2, 1), ("C", 2, 3), ("C", 1, 3)]
             ]},
        ],
    }
    if firefox:
        def thread(name, tid, weight_type, weights):
            return {
                "name": name, "tid": tid, "stringArray": ["first", "other", "hot"],
                "funcTable": {"name": [0, 1, 2]}, "frameTable": {"func": [0, 1, 2]},
                "stackTable": {"frame": [0, 2, 1, 2], "prefix": [None, 0, None, 2]},
                "samples": {"stack": [1, 0, 3, None], "weightType": weight_type, "weight": weights},
            }
        report = {"threads": [thread("native", 7, "samples", [3, 1, 2, 100]),
                              thread("allocations", 8, "bytes", [2048, 1024, 512, 100])]}
    driver.act("performance-open")
    driver.act("performance-import", report=json.dumps(report), identity=identity,
               format="firefox" if firefox else "speedscope")
    driver.act("performance-call-tree", firefox=firefox)
    if not firefox:
        driver.act("performance-tree-source")
        fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], source.index("def hot"))
        driver.act("append", path=path, text="\n# unsaved draft\n")
        draft = driver.act("construction-source", path=path)
        driver.act("editor-position", path=path, anchor=0, head=0)
        driver.act("performance-open")
        driver.act("performance-tree-source", retained=True, stale=True)
        assert driver.act("editor-position", path=path)["head"] == 0
        assert driver.act("construction-source", path=path) == draft
        assert (root/path).read_text() == source
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    if firefox:
        print("PASS: processed Firefox call trees retain caller weights and separate sample and byte threads")
    else:
        print("PASS: profile call trees retain separate callers, recursive self cost, and measured scopes")


def prepare_profile_source(root, live):
    path = "Workload.md"
    code = "def hot():\n    return 1\nfor _ in range(3):\n    hot()\n"
    source = f'# Workload\n<hick:file path="app.py">\n{code}</hick:file>\n'
    (root/path).write_text(source)
    if not live:
        (root/"app.py").write_text(code)
    return path, source


def check_profile_source(driver, fixture, root, path, source, size, live):
    hotspot = f"hot · {path}:3" if live else "hot · app.py:1 → document"
    driver.act("performance-open")
    if live:
        driver.act("performance-capture-python", path=path, hotspot=hotspot)
    else:
        import_profile_source(driver, root, path)
    driver.act("performance-hotspot", path=path, hotspot=hotspot)
    fixture.eventually(lambda: driver.act("editor-position", path=path)["head"], source.index("def hot"))

    driver.act("append", path=path, text="\n# unsaved edit\n")
    draft = driver.act("construction-source", path=path)
    position = driver.act("editor-position", path=path, anchor=0, head=0)
    driver.act("performance-open", via="search")
    driver.act("performance-hotspot", path=path, hotspot=hotspot, retained=True, stale=True,
               runMode="confined-python" if live else "import")
    assert driver.act("editor-position", path=path)["head"] == position["head"]
    assert driver.act("construction-source", path=path) == draft
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root/path).read_text() == source
    if live:
        assert not (root/"app.py").exists()
    print("PASS: profiler hotspots reach matching author text and preserve a changed draft")


def import_profile_source(driver, root, path):
    identity = {
        "collector": "recorded-fixture", "version": "1", "configuration": "function-profile",
        "scope": ".", "source_hashes": {
            file: hashlib.sha256((root/file).read_bytes()).hexdigest()
            for file in ("app.py", path)
        },
    }
    report = json.dumps({"elapsed_seconds":1,"functions":[{
        "name":"hot","file":"app.py","line":1,"total_calls":3,"primitive_calls":3,
        "self_seconds":0.1,"cumulative_seconds":0.2,
    }]})
    driver.act("performance-import", report=report, identity=identity)


def main():
    spec=importlib.util.spec_from_file_location("simple_fixture",ROOT/"scripts/test-simple-browser.py")
    fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
    with tempfile.TemporaryDirectory(prefix="hickory-coverage-ui-") as temporary:
        root=Path(temporary)/"workspace";root.mkdir()
        lua = "--lua" in sys.argv
        bats = "--bats" in sys.argv
        go = "--go" in sys.argv
        dotnet = "--dotnet" in sys.argv
        dotnet_solution = "--dotnet-solution" in sys.argv
        dotnet_mixed = "--dotnet-mixed" in sys.argv
        pytest = "--pytest" in sys.argv
        node_map = next((mode for mode in ("inline", "external", "mismatched", "dist")
                         if f"--profile-node-{mode}" in sys.argv), None)
        node_profile = node_map is not None or "--profile-node" in sys.argv
        dotnet_profile = "--profile-dotnet" in sys.argv
        firefox_tree = "--profile-firefox-tree" in sys.argv
        profile_tree = firefox_tree or "--profile-call-tree" in sys.argv
        live_profile = "--profile-python" in sys.argv
        profile_source = live_profile or profile_tree or "--profile-source" in sys.argv
        if node_profile:
            path, source = prepare_node_profile(root, node_map)
        elif dotnet_profile:
            path, source = prepare_dotnet_profile(root)
        elif profile_source:
            path, source = prepare_profile_source(root, live_profile)
        elif pytest:
            path, source = prepare_pytest_coverage(root)
        elif dotnet_mixed:
            path, source = prepare_mixed_vstest_solution(root)
        elif dotnet_solution:
            path, source = prepare_vstest_solution(root)
        elif dotnet:
            path, source = prepare_vstest_coverage(root)
        elif go:
            path, source = prepare_go_coverage(root)
        elif bats:
            path, source = prepare_bats_coverage(root)
        elif lua:
            path, source = prepare_lua(root)
        else:
            (root/"Cargo.toml").write_text('[package]\nname="coverage_ui_witness"\nversion="0.1.0"\nedition="2024"\n[lib]\npath="lib.rs"\n')
            source = (
                '#[test] fn coverage_ui_case() { panic!("discovery must not execute this body"); }\n'
                '#[test] fn coverage_extra_case() { assert!(true); }\n'
            )
            path = "lib.rs"
            (root / path).write_text(source)
        environment={**os.environ,"HICKORY_STATE_DIR":str(Path(temporary)/"state")};processes=[];driver=None
        try:
            with socket.socket() as reservation:reservation.bind(("127.0.0.1",0));port=reservation.getsockname()[1]
            ui=f"http://127.0.0.1:{port}"
            engine=fixture.start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE",str(ROOT/"target/source-edit-focus/debug/examples/engine_client")),str(root),"window",ui],env=environment);processes.append(engine);backend=fixture.origin(engine)
            vite=fixture.start(["node","node_modules/vite/bin/vite.js","--config","vite.simple.config.ts","--host","127.0.0.1","--port",str(port),"--strictPort"],cwd=ROOT/"apps/web",env={**environment,"HICKORY_API_ORIGIN":backend});processes.append(vite)
            driver=fixture.BrowserDriver(fixture.origin(vite)+"/simple.html");driver.act("open",path=path);driver.act("remember-editor",path=path);size=driver.act("editor-size",path=path)
            if node_profile:
                check_node_profile(driver, fixture, root, path, source, size, node_map)
                return
            if dotnet_profile:
                check_dotnet_profile(driver, root, path, source, size)
                return
            if profile_tree:
                check_call_tree(driver, fixture, root, path, source, size, firefox_tree)
                return
            if profile_source:
                check_profile_source(driver, fixture, root, path, source, size, live_profile)
                return
            if pytest:
                check_pytest_discovery(driver, fixture, root, path, source, size)
                return
            if dotnet_solution or dotnet_mixed:
                check_vstest_solution(driver, fixture, root, path, source, size, mixed=dotnet_mixed)
                return
            if dotnet:
                check_vstest_coverage(driver, fixture, root, path, source, size)
                return
            if go:
                check_go_coverage(driver, fixture, root, path, source, size)
                return
            if bats:
                check_bats_coverage(driver, fixture, root, path, source, size)
                return
            if lua:
                check_lua(driver, fixture, root, path, source, size)
                return
            driver.act("coverage-open");listing=driver.act("coverage-discover");assert "coverage_ui_case" in listing and "discovered" in listing,listing
            assert driver.act("editor-size",path=path)==size
            identity={"collector":"import-witness","version":"1","configuration":"fixture","scope":".","source_hashes":{path:hashlib.sha256(source.encode()).hexdigest()}}
            result=driver.act("coverage-import",report=f"SF:{path}\nDA:1,1\nDA:2,1\nend_of_record\n",identity=identity);assert "2 / 2 executable lines covered" in result,result
            driver.act("coverage-source", path=path)
            fixture.eventually(lambda: driver.act("caret-offset", path=path), len(source.splitlines(keepends=True)[0]))
            assert driver.act("editor-is-retained", path=path)
            fixture.eventually(lambda: driver.act("coverage-marks"), 2)
            coverage = driver.act("coverage-gutter")
            assert coverage["before"] == coverage["after"] and any(coverage["before"]["following"]), coverage
            icons = coverage["icons"]
            assert len({(icon["x"], icon["y"]) for icon in icons}) == len(icons), icons
            assert len({icon["x"] for icon in icons}) > 1, icons
            labels = {icon["label"] for icon in icons}
            assert {"Inspect source tests: coverage_ui_case", "Debug lib.rs", "Run lib.rs", "Launch profiles for lib.rs"} <= labels, labels
            assert any(label.startswith("Coverage ") for label in labels), labels
            driver.act("coverage-close")

            tests = driver.act("source-tests-gutter", name="coverage_ui_case")
            assert tests["before"] == tests["after"] and tests["icons"] == icons, tests
            assert "coverage_ui_case" in tests["text"], tests
            assert driver.act("editor-size", path=path) == size
            driver.act("source-tests-close")
            driver.act("append",path=path,text="// unsaved coverage draft\n");fixture.eventually(lambda:driver.act("coverage-marks"),0);draft=driver.act("search-source",path=path)
            driver.act("coverage-open");driver.act("coverage-source",path=path,stale=True);assert "Source changed" in driver.act("coverage-state")
            driver.act("coverage-close");assert driver.act("search-source",path=path)==draft;assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
            print("PASS: actual runner discovery, report import, exact/stale navigation and retained editor geometry/draft")
        finally:
            if driver:driver.close()
            for process in reversed(processes):fixture.stop(process)
if __name__=="__main__":main()
