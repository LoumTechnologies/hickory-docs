<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Exercise source tests through the existing menu

For maintainers changing the floating source-test interaction.

Start a dependency-free crate with isolated engine state and a local Vite server. Reuse the browser fixture only for process lifetime and the production command driver.

Use `--csharp` with the .NET 10 SDK on PATH and the xUnit packages available
through NuGet. The fixture publishes the bytes shown in its Markdown author,
opens the gutter on a qualified multiline attribute, and checks VSTest output
and the editor's retained state. A sibling with a similar name records an
unexpected execution, and a quoted attribute is checked for absence from the
gutter.

Use `--gradle` for the nested Markdown fixture. Set `HICK_GRADLE_DEBUG_WITNESS`
to the Gradle fixture that holds the wrapper distribution properties. The
Java debug tools must be installed in its parent workspace, and Java and
Gradle must be on PATH. This reuses the same browser actions as the saved and
authored Python checks.

Use `--gradle-kotlin` to run the same source-gutter flow against an intentional
Kotlin assertion failure. Continue must leave a nonzero runner exit on the
retained process receipt, with the sibling test still excluded. Check the
paused local inline and check watch evaluation in the selected debugger frame.

Use `--minitest` with Ruby and Minitest installed. The fixture writes two
classes with identically named methods in one authored file block, then
uses the source gutter to select exactly one class. The fixture publishes an
exact copy of the generated test file, as source Run checks the saved runtime
source and contributor fingerprints before it launches. Use `--minitest-debug`
with the Ruby debug gem available to replay the same selection at an authored
breakpoint, evaluate a Watch, and retain a failing exit from private generated
source. Use `--ruby-program` to exercise the standalone launch profile,
including its arguments and environment, without publishing either file.
Use `--ruby-program-plain` for the same profile on saved physical source.

Use `--maven-kotlin` with `HICK_MAVEN_DEBUG_WITNESS` pointing to the Maven
fixture and Maven on PATH. Reuse the same Kotlin method and authoring trace
while evaluating an arithmetic watch and checking the Surefire failure output
from the selected POM.

<ui:copy id="source-tests-browser-setup">
"""Focused real-engine source-test menu and retained-editor acceptance."""
import importlib.util
import json
import os
import shutil
from pathlib import Path
import socket
import sys
import tempfile
import time
ROOT=Path(__file__).resolve().parents[1]

def prepare_jvm_debug(root, project, *, kotlin, maven):
    sentinel=json.dumps(str(root/"sibling-ran.txt"))
    java=f"""package witness;
import org.junit.Test;
import static org.junit.Assert.assertEquals;
import java.nio.file.Files;
import java.nio.file.Path;
public class Checks {{
  @Test public void chosen() {{
    int selected_value = 41;
    assertEquals(41, selected_value); // source-test-breakpoint
  }}
  @Test public void sibling() throws Exception {{
    Files.writeString(Path.of({sentinel}), "unexpected sibling execution");
  }}
}}
"""
    kotlin_test=f"""package witness

import org.junit.Test
import org.junit.Assert.assertEquals
import java.nio.file.Files
import java.nio.file.Path

class Checks {{
  @Test fun chosen() {{
    val selected_value = 41
    assertEquals(42, selected_value) // source-test-breakpoint
  }}

  @Test fun sibling() {{
    Files.writeString(Path.of({sentinel}), "unexpected sibling execution")
  }}
}}
"""
    test_path="kotlin/witness/Checks.kt" if kotlin else "java/witness/Checks.java"
    test_source=kotlin_test if kotlin else java
    if maven:
        pom=(project/"pom.xml").read_text()
        build_files=f'<h:file path="app/pom.xml">\n{pom}</h:file>\n'
    else:
        build=(project/"app/build.gradle").read_text() if kotlin else (
            'plugins { id "java" }\nrepositories { mavenCentral() }\n'
            'dependencies { testImplementation "junit:junit:4.13.2" }\n'
        )
        properties=(project/"gradle/wrapper/gradle-wrapper.properties").read_text()
        build_files=(
            '<h:file path="settings.gradle">\nrootProject.name = "witness"\ninclude ":app"\n</h:file>\n'
            '<h:file path="gradlew" executable="true">\n#!/bin/sh\nexec gradle "$@"\n</h:file>\n'
            f'<h:file path="gradle/wrapper/gradle-wrapper.properties">\n{properties}</h:file>\n'
            f'<h:file path="app/build.gradle">\n{build}</h:file>\n'
        )
    source=(
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Debug a JUnit test in its author\n'
        f'{build_files}<h:file path="app/src/test/{test_path}">\n{test_source}</h:file>\n</h:doc>\n'
    )
    path="guides/Tests.md"
    (root/path).parent.mkdir()
    (root/path).write_text(source)
    return path,source

def prepare_minitest(root, *, debug=False):
    sentinel = json.dumps(str(root / "ruby-sibling-ran.txt"))
    selected = (
        '      selected_value = 41\n'
        '      assert_equal 42, selected_value # source-test-breakpoint\n'
    ) if debug else (
        '      puts "CHOSEN_MINITEST_RAN"\n'
        '      assert_equal 4, 2 + 2\n'
    )
    source = (
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Minitest filter witness\n'
        '<h:file path="test/witness_test.rb">\n'
        'require "minitest/autorun"\n'
        'module Example\n'
        '  class Chosen < Minitest::Test\n'
        '    def test_shared\n'
        f'{selected}    end\n'
        '  end\n'
        '  class Other < Minitest::Test\n'
        '    def test_shared\n'
        f'      File.write({sentinel}, "unexpected sibling execution")\n'
        '      flunk "wrong class ran"\n'
        '    end\n'
        '  end\n'
        'end\n</h:file>\n</h:doc>\n'
    )
    path = "RubyTests.md"
    (root / path).write_text(source)
    generated = root / "test/witness_test.rb"
    if not debug:
        generated.parent.mkdir()
        generated.write_text(source.split('<h:file path="test/witness_test.rb">\n',1)[1].split("</h:file>",1)[0])
    return path, source

def prepare_ruby_program(root, *, plain):
    profile = json.dumps({"version": 1, "profiles": [{
        "id": "ruby-app", "name": "Ruby application", "program": "app.rb",
        "args": ["profile argument"], "env": {"HICKORY_RUBY_WITNESS": "profile environment"},
        "default": True,
    }]})
    program = (
        'value = 41\n'
        'puts "#{ENV.fetch(\'HICKORY_RUBY_WITNESS\')}:#{ARGV.fetch(0)}:#{value}" # ruby-launch-breakpoint\n'
        'exit 3\n'
    )
    if plain:
        path,source = "app.rb",program
        (root/".hick-launch.json").write_text(profile + "\n")
    else:
        path = "RubyProgram.md"
        source = (
            '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n'
            f'<h:file path="app.rb">\n{program}</h:file>\n'
            f'<h:file path=".hick-launch.json">\n{profile}\n</h:file>\n</h:doc>\n'
        )
    (root / path).write_text(source)
    return path, source

def ruby_program_flow(driver, root, path, source, fixture):
    driver.act("file-command",command="Open File",path=path)
    driver.act("remember-editor",path=path)
    size=driver.act("editor-size",path=path)
    marker=next(index for index,line in enumerate(source.splitlines(),1) if "ruby-launch-breakpoint" in line)
    driver.act("debug-breakpoint",line=marker)
    driver.act("debug-start",path="app.rb")
    fixture.eventually(lambda:any("paused" in state for state in driver.act("debug-state")),True)
    assert any(event.get("line")==marker-1 for event in driver.act("debug-wire") if event.get("event")=="stopped")
    assert driver.act("debug-watch",expression="value + 1",expected="42")=="42"
    driver.act("debug-continue",shortcutPath=path)
    fixture.eventually(lambda:any(event.get("event")=="finished" for event in driver.act("debug-wire")),True)
    events=driver.act("debug-wire")
    finish=next(index for index,event in enumerate(events) if event.get("event")=="finished")
    assert events[finish]["exit_code"]==3,events[finish]
    output="".join(row.get("output","") for row in events[:finish] if row.get("event")=="run_output")
    assert "profile environment:profile argument:41" in output,output
    assert driver.act("editor-is-retained",path=path)
    assert driver.act("editor-size",path=path)==size
    assert (root/path).read_text()==source
    if path != "app.rb":
        assert not (root/"app.rb").exists()
        assert not (root/".hick-launch.json").exists()
    print("PASS standalone Ruby Debug: source pause, profile inputs, Watch, process exit, unchanged editor and saved source")

def prepare_csharp(root):
    target = "app/Checks.cs"
    sentinel = json.dumps(str(root / "sibling-ran.txt"))
    tests = f'''namespace Witness;
public class Checks {{
    private const string Example = """
        [Fact] public void QuotedExample() {{}}
        """;

    [Xunit.Trait("area", "source-tests"),
        global::Xunit.FactAttribute]
    public void Selected() => Xunit.Assert.Equal(42, 40 + 2);

    [Xunit.Fact]
    public void SelectedOther() {{
        System.IO.File.WriteAllText({sentinel}, "unexpected sibling execution");
    }}
}}
'''
    manifest = """<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
    <IsTestProject>true</IsTestProject>
    <NuGetAudit>false</NuGetAudit>
  </PropertyGroup>
  <ItemGroup>
    <PackageReference Include="Microsoft.NET.Test.Sdk" Version="18.0.1" />
    <PackageReference Include="xunit" Version="2.9.3" />
    <PackageReference Include="xunit.runner.visualstudio" Version="3.1.5" />
  </ItemGroup>
</Project>
"""
    (root / "app").mkdir()
    (root / "app/Checks.csproj").write_text(manifest)
    (root / target).write_text(tests)
    path = "CSharpTests.md"
    source = (
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# C# source tests\n'
        f'<h:file path="app/Checks.csproj">\n{manifest}</h:file>\n'
        f'<h:file path="{target}">\n{tests}</h:file>\n</h:doc>\n'
    )
    (root / path).write_text(source)
    return path, source, target, tests

def prepare_phpunit(root):
    runner = root / "vendor/bin/phpunit"
    runner.parent.mkdir(parents=True)
    shutil.copyfile(Path(os.environ["HICK_PHPUNIT_WITNESS"]), runner)
    (root / "composer.json").write_text('{"name":"fixture/example","require-dev":{"phpunit/phpunit":"^12"}}\n')
    test_source = r"""<?php
namespace Sample\Tests;
use PHPUnit\Framework\TestCase;
use PHPUnit\Framework\Attributes\DataProvider;
final class WidgetTest extends TestCase {
    public static function cases(): array { return [[7], [8]]; }
    #[DataProvider('cases')]
    public function testSelected(int $number): void {
        echo "SELECTED_DATA:$number\n";
        self::assertGreaterThan(0, $number);
    }
    public function testSelectedSibling(): void {
        echo "PHPUNIT_SIBLING_RAN\n";
        self::assertTrue(false);
    }
}
"""
    path, target = "Cases.md", "WidgetTest.php"
    source = ('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n<h:file path="WidgetTest.php">\n'
        + test_source + '</h:file>\n</h:doc>\n')
    (root / path).write_text(source)
    (root / target).write_text(test_source)
    return path, source, target, test_source

def prepare_bats(root):
    target = "spec/-a space.bats"
    script = """@test "literal [1]+$" {
  [ 2 -eq 2 ]
}
@test "literal 1$" {
  echo BATS_SIBLING_RAN >&3
  return 1
}
function regular_case { # @test
  echo BATS_SIBLING_RAN >&3
  return 1
}
"""
    source = f'<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n<h:file path="{target}">\n{script}</h:file>\n</h:doc>\n'
    path = "Bats.md"
    (root/path).write_text(source)
    (root/target).parent.mkdir()
    (root/target).write_text(script)
    return path, source, target, script

def prepare_busted(root):
    target = "spec/a space_spec.lua"
    script = """describe("Outer", function()
  describe("Nested", function()
    it("chosen [1]+", function()
      print("CHOSEN_BUSTED_RAN")
      assert.are.equal(42, 40 + 2)
    end)
  end)
  it("chosen [1]+", function()
    error("BUSTED_SIBLING_RAN")
  end)
end)
"""
    source = f'<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n<h:file path="{target}">\n{script}</h:file>\n</h:doc>\n'
    path = "Busted.md"
    (root/path).write_text(source)
    (root/target).parent.mkdir()
    (root/target).write_text(script)
    return path, source, target, script

def prepare_run_only_scripts(root, *, fsharp, php=False):
    # Use the same retained editor and launch-profile assertions across providers.
    if fsharp:
        scripts = [("witness.fsx",
            'printfn "%s:%s" (System.Environment.GetEnvironmentVariable("HICK_SCRIPT")) fsi.CommandLineArgs[1]')]
    elif php:
        scripts = [("witness.php",
            '<?php echo getenv("HICK_SCRIPT"), ":", $argv[1], ":", $argv[2], PHP_EOL;')]
    else:
        scripts = [
            ("witness.lua", 'print(os.getenv("HICK_SCRIPT") .. ":" .. arg[1] .. ":" .. arg[2])'),
            ("witness.bash", '[[ ${BASH_VERSION} ]] && printf "%s:%s:%s\\n" "$HICK_SCRIPT" "$1" "$2"'),
            ("witness.sh", 'printf "%s:%s:%s\\n" "$HICK_SCRIPT" "$1" "$2"'),
        ]
    blocks, profiles, expected = [], [], []
    for filename, body in scripts:
        target = f"scripts/{filename}"
        blocks.append(f'<h:file path="{target}">\n{body}\n</h:file>\n')
        witness = filename.rsplit(".", 1)[-1] + "-profile"
        args = ["two words"] if fsharp else ["--literal", "two words"]
        expected.append((target, ":".join([witness, *args])))
        profiles.append({"id":f"app:{target}", "name":f"Run {filename}", "program":target,
            "cwd":"scripts", "args":args, "env":{"HICK_SCRIPT":witness}})
    source = (
        '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n' + "".join(blocks)
        + '<h:file path=".hick-launch.json">\n' + json.dumps({"version":1,"profiles":profiles})
        + '\n</h:file>\n</h:doc>\n'
    )
    path = "Scripts.md"
    (root/path).write_text(source)
    return path, source, expected

def main():
    spec=importlib.util.spec_from_file_location("simple_fixture",ROOT/"scripts/test-simple-browser.py")
    fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
    csharp="--csharp" in sys.argv
    phpunit="--phpunit" in sys.argv
    bats="--bats" in sys.argv
    busted="--busted" in sys.argv
    fsharp_script="--fsharp-script" in sys.argv
    php_script="--php-script" in sys.argv
    run_only=fsharp_script or php_script or "--lua-shell-scripts" in sys.argv
    ruby_plain="--ruby-program-plain" in sys.argv
    ruby_program=ruby_plain or "--ruby-program" in sys.argv
    minitest_debug="--minitest-debug" in sys.argv
    minitest=minitest_debug or "--minitest" in sys.argv
    maven="--maven-kotlin" in sys.argv
    kotlin=maven or "--gradle-kotlin" in sys.argv
    project=None
    if maven:
        project=Path(os.environ["HICK_MAVEN_DEBUG_WITNESS"]).resolve()
    elif kotlin or "--gradle" in sys.argv:
        project=Path(os.environ["HICK_GRADLE_DEBUG_WITNESS"]).resolve()
    with tempfile.TemporaryDirectory(prefix="hickory-source-test-ui-",dir=project.parent if project else None) as temporary:
        root=Path(temporary)/"workspace";root.mkdir()
        debug=project is not None or minitest_debug or "--debug" in sys.argv;captured="--captured" in sys.argv
        if csharp:
            path,source,test_path,test_source=prepare_csharp(root)
        elif phpunit:
            path,source,test_path,test_source=prepare_phpunit(root)
        elif bats or busted:
            prepare = prepare_bats if bats else prepare_busted
            path,source,test_path,test_source=prepare(root)
        elif run_only:
            path,source,script_runs=prepare_run_only_scripts(root,fsharp=fsharp_script,php=php_script)
        elif ruby_program:
            path,source=prepare_ruby_program(root,plain=ruby_plain)
        elif minitest:
            path,source=prepare_minitest(root,debug=minitest_debug)
        elif project:
            path,source=prepare_jvm_debug(root,project,kotlin=kotlin,maven=maven)
        elif debug:
            native_spec=importlib.util.spec_from_file_location("native_debug_fixture",ROOT/"scripts/test-native-debug.py")
            native=importlib.util.module_from_spec(native_spec);native_spec.loader.exec_module(native)
            native.prepare_source_tests(root)
            venv=Path(os.environ.get("HICKORY_THREAD_TEST_VENV",str(ROOT/"target/thread-debug-env"))).resolve()
            assert (venv/"bin/python").is_file(),"Prepare the explicit debugpy/pytest fixture environment first"
            (root/".venv").symlink_to(venv,target_is_directory=True)
            path="test_doc.md" if captured else "test_choice.py";source=(root/path).read_text()
        else:
            (root/"Cargo.toml").write_text('[package]\nname="test_ui_witness"\nversion="0.1.0"\nedition="2024"\n[lib]\npath="lib.rs"\n')
            source="#[test] fn ui_source_witness() { assert_eq!(2 + 2, 4); }\n#[test] fn ui_extra_witness() { assert!(true); }\n"
            path="lib.rs";(root/path).write_text(source)
        environment={**os.environ,"HICKORY_STATE_DIR":str(Path(temporary)/"state")};processes=[];driver=None
        try:
            with socket.socket() as reservation:reservation.bind(("127.0.0.1",0));port=reservation.getsockname()[1]
            ui=f"http://127.0.0.1:{port}"
            engine=fixture.start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE",str(ROOT/"target/source-edit-focus/debug/examples/engine_client")),str(root),"window",ui],env=environment);processes.append(engine)
            backend=fixture.origin(engine)
            vite=fixture.start(["node","node_modules/vite/bin/vite.js","--config","vite.simple.config.ts","--host","127.0.0.1","--port",str(port),"--strictPort"],cwd=ROOT/"apps/web",env={**environment,"HICKORY_API_ORIGIN":backend});processes.append(vite)
            driver=fixture.BrowserDriver(fixture.origin(vite)+"/simple.html")
</ui:copy>

Use adjacent one-line tests to exercise a test action beside an existing debug action, then verify that opening the gutter menu does not move another populated row. The gutter opens a fresh inspection. Also use the actual Edit menu, inspect source candidates and run a name filter. Read only the selected disposable run and require the real runner's success output. The editor must retain its DOM identity and dimensions beneath the floating surface.

<ui:copy id="source-tests-browser-run">
            if run_only:
                driver.act("file-command",command="Open File",path=path)
                driver.act("remember-editor",path=path)
                size=driver.act("editor-size",path=path)
                for target, output in script_runs:
                    driver.act("workbook-run",path=path,target=target,runOnly=True)
                    driver.act("workbook-output",text=output)
                assert driver.act("editor-is-retained",path=path)
                assert driver.act("editor-size",path=path)==size
                assert (root/path).read_text()==source
                assert not (root/"scripts").exists()
                assert not (root/".hick-launch.json").exists()
                print("PASS authored Run with profile arguments, environment and private source:",
                    ", ".join(target for target, _ in script_runs))
                return
            if ruby_program:
                try:
                    ruby_program_flow(driver,root,path,source,fixture)
                except Exception:
                    print("DEBUG WIRE",driver.act("debug-wire"),flush=True)
                    print("DEBUG UI",driver.act("debug-diagnostics"),flush=True)
                    raise
                return
            if csharp:
                driver.act("open", path=path)
                driver.act("remember-editor", path=path)
                size = driver.act("editor-size", path=path)
                gutter = driver.act("source-tests-gutter", name="Selected")
                assert gutter["before"] == gutter["after"], gutter
                assert "Selected · syntax" in gutter["text"], gutter
                assert not driver.act("capability-ui", path=path, kind="test", name="QuotedExample")
                try:
                    driver.act("source-tests-run")
                except AssertionError:
                    print(driver.act("source-tests-state")["text"], flush=True)
                    raise
                deadline = time.monotonic() + 60
                while time.monotonic() < deadline:
                    result = driver.act("source-tests-refresh-run")["text"]
                    if "exit 0" in result and '{"kind":"finished","executed":1,"failed":0}' in result:
                        break
                    if "exit 1" in result:
                        raise AssertionError(result)
                    time.sleep(.2)
                else:
                    raise AssertionError(result)
                assert not (root / "sibling-ran.txt").exists()
                driver.act("source-tests-source")
                fixture.eventually(lambda: driver.act("editor-position", path=path)["head"],
                                   source.index("Selected()"))
                assert driver.act("editor-is-retained", path=path)
                assert driver.act("editor-size", path=path) == size
                assert (root / path).read_text() == source
                assert (root / test_path).read_text() == test_source
                print("PASS authored C#: qualified gutter, one real VSTest case, source navigation and retained editor")
                return
            if phpunit or bats or busted or minitest and not minitest_debug:
                driver.act("open",path=path);driver.act("remember-editor",path=path)
                size=driver.act("editor-size",path=path)
                name = "literal [1]+$" if bats else ("Outer Nested chosen [1]+" if busted else "Example::Chosen#test_shared")
                if phpunit:
                    name = r"Sample\Tests\WidgetTest::testSelected"
                gutter=driver.act("source-tests-gutter",name=name)
                assert gutter["before"]==gutter["after"],gutter
                driver.act("source-tests-run")
                deadline=time.monotonic()+30
                while time.monotonic()<deadline:
                    result=driver.act("source-tests-refresh-run")["text"]
                    if phpunit:
                        expected_output = ("SELECTED_DATA:7", "SELECTED_DATA:8", "2 tests, 2 assertions")
                    elif bats:
                        expected_output = ("1..1", "ok 1 literal [1]+$")
                    elif busted:
                        expected_output = ("CHOSEN_BUSTED_RAN", "1 success / 0 failures / 0 errors")
                    else:
                        expected_output = ("CHOSEN_MINITEST_RAN", "1 runs, 1 assertions, 0 failures")
                    if all(fragment in result for fragment in expected_output):
                        break
                    time.sleep(.2)
                else:
                    raise AssertionError(result)
                if phpunit:
                    assert "PHPUNIT_SIBLING_RAN" not in result
                    assert (root/test_path).read_text()==test_source
                elif bats or busted:
                    assert "BATS_SIBLING_RAN" not in result and "BUSTED_SIBLING_RAN" not in result
                    assert (root/test_path).read_text()==test_source
                else:
                    assert not (root/"ruby-sibling-ran.txt").exists()
                    expected = source.split('<h:file path="test/witness_test.rb">\n',1)[1].split("</h:file>",1)[0]
                    assert (root/"test/witness_test.rb").read_text()==expected
                driver.act("source-tests-close")
                assert driver.act("editor-is-retained",path=path)
                assert driver.act("editor-size",path=path)==size
                assert (root/path).read_text()==source
                framework = "Bats" if bats else ("Lua Busted" if busted else "Ruby Minitest")
                if phpunit:
                    framework = "PHPUnit"
                print(f"PASS authored {framework}: exact filter, retained editor and saved source")
                return
            if debug:
                try:
                    test_name="Example::Chosen#test_shared" if minitest_debug else (
                        "witness.Checks.chosen" if project else "test_selected"
                    )
                    debug_flow(driver,root,path,source,fixture,test_name=test_name,
                               expected_exit=1 if kotlin or minitest_debug else 0,
                               maven=maven, minitest=minitest_debug)
                    if minitest_debug:
                        assert not (root/"test").exists()
                        assert not (root/"ruby-sibling-ran.txt").exists()
                    if project:
                        assert set((root/"guides").iterdir())=={root/path}
                        assert not (root/"guides/app").exists()
                except Exception:
                    print("DEBUG WIRE",driver.act("debug-wire"),flush=True)
                    print("DEBUG UI",driver.act("debug-diagnostics"),flush=True)
                    raise
                return
            driver.act("open",path=path);driver.act("remember-editor",path=path);size=driver.act("editor-size",path=path)
            gutter=driver.act("source-tests-gutter",name="ui_source_witness")
            assert gutter["before"]==gutter["after"],gutter
            assert "ui_source_witness" in gutter["text"],gutter
            assert driver.act("editor-size",path=path)==size
            driver.act("source-tests-close")
            driver.act("source-tests-open");result=driver.act("source-tests-read")
            assert "ui_source_witness" in result["text"] and result["runEnabled"],result
            assert driver.act("editor-size",path=path)==size
            assert driver.act("editor-is-retained",path=path)
            driver.act("source-tests-source")
            fixture.eventually(lambda:driver.act("caret-offset",path=path),len("#[test] fn "))
            driver.act("source-tests-open")
            driver.act("source-tests-run")
            deadline=time.monotonic()+40
            while time.monotonic()<deadline:
                result=driver.act("source-tests-refresh-run")
                if "ui_source_witness ... ok" in result["text"] and "test result: ok." in result["text"]:break
                time.sleep(.2)
            else:raise AssertionError(result)
</ui:copy>

Close and reopen the surface after a draft edit. Old candidates must be disabled; refreshing must read the draft without saving it; execution stays disabled for that draft while the earlier run and editor state remain available.

<ui:copy id="source-tests-browser-retention">
            assert "Files were not frozen during execution" in driver.act("source-tests-revisions")
            driver.act("source-tests-close");driver.act("append",path=path,text="// retained unsaved draft\n")
            draft=driver.act("search-source",path=path)
            driver.act("source-tests-open");result=driver.act("source-tests-state")
            assert "Stale observation" in result["text"] and not result["runEnabled"],result
            result=driver.act("source-tests-read");assert not result["runEnabled"] and "Save this current owned source" in result["text"],result
            assert "Retained test runs (1)" in result["text"],result
            # Already-dirty buffers publish capability revisions without rerendering the shell.
            driver.act("source-tests-edit",path=path,text="// another unsaved edit\n")
            result=driver.act("source-tests-state");assert not result["runEnabled"] and "Stale observation" in result["text"],result
            draft=driver.act("search-source",path=path)
            assert driver.act("editor-size",path=path)==size
            driver.act("source-tests-close")
            assert driver.act("editor-is-retained",path=path)
            assert driver.act("search-source",path=path)==draft
            assert (root/path).read_text()==source,"Inspection or execution saved a draft"
            print("PASS source tests UI: menu, real test output, retained sessions/editor/draft, stale refusal, unchanged code geometry and disk")
        finally:
            if driver:driver.close()
            for process in reversed(processes):fixture.stop(process)

</ui:copy>

The test Debug witness reuses the maintained Python family fixture. A real user
breakpoint is placed in the selected body before opening its source-adjacent
candidate action. The first run proves locals, watch evaluation and retained
session navigation; the second runs the same choice to completion. Only that
completed run can establish that the sibling sentinel was never written. These
are process observations, not collected per-case verdicts.

<ui:copy id="source-tests-browser-debug-flow">
def debug_flow(driver,root,path,source,fixture,*,test_name="test_selected",expected_exit=0,maven=False,minitest=False):
    def wait_state(fragment):
        deadline=time.monotonic()+30
        while time.monotonic()<deadline:
            state=driver.act("debug-state")
            if any(fragment.lower() in value.lower() for value in state):return state
            time.sleep(.1)
        raise AssertionError({"state":state,"diagnostic":driver.act("debug-diagnostics")})
    marker=next(index for index,line in enumerate(source.splitlines(),1) if "source-test-breakpoint" in line)
    driver.act("file-command",command="Open File",path=path);driver.act("remember-editor",path=path);size=driver.act("editor-size",path=path)
    fixture.eventually(lambda:driver.act("editor-write-state",path=path),{"readOnly":False,"editable":True})
    driver.act("debug-breakpoint",line=marker)
    gutter=driver.act("source-tests-gutter",name=test_name)
    assert gutter["before"]==gutter["after"],gutter
    record=driver.act("source-tests-debug",filter=test_name)
    assert "Process state and exit code are not collected test verdicts" in record,record
    driver.act("source-tests-debug-link");wait_state("paused")
    stops=[event for event in driver.act("debug-wire") if event.get("event")=="stopped"]
    expression, expected = ("selected_value + 1", "42") if maven or minitest else ("selected_value", "41")
    assert driver.act("debug-watch",expression=expression,expected=expected)==expected
    assert any(event.get("line")==marker-1 for event in stops),(marker,stops)
    fixture.eventually(lambda:any("selected_value = 41" in value for value in driver.act("debug-values")),True)
    assert driver.act("editor-is-retained",path=path)
    assert driver.act("editor-size",path=path)==size
    position=driver.act("editor-position",path=path)
    driver.act("source-tests-open");record=driver.act("source-tests-debug-records")
    assert test_name in record and "name_filter" in record,record
    driver.act("source-tests-debug-link");assert driver.act("editor-position",path=path)==position
    driver.act("debug-stop");fixture.eventually(lambda:any(event.get("event")=="ended" for event in driver.act("debug-wire")),True)
    # Prepare a second explicit choice; never use ordinary Debug again.
    driver.act("source-tests-open");driver.act("source-tests-read")
    driver.act("source-tests-debug",filter=test_name);driver.act("source-tests-debug-link");wait_state("paused")
    driver.act("debug-continue",shortcutPath=path);wait_state("finished")
    if expected_exit!=0:
        events=driver.act("debug-wire")
        index,finished=next((i,event) for i,event in enumerate(events) if event.get("event")=="finished")
        assert finished.get("exit_code")==expected_exit,finished
        output="".join(event.get("output","") for event in events[:index]
                       if event.get("session")==finished["session"] and event.get("event")=="run_output")
        failure = ("Checks.chosen", "BUILD FAILURE") if maven else ("chosen FAILED", "BUILD FAILED")
        if minitest:
            failure=("1 runs, 1 assertions, 1 failures", "test_shared")
        assert all(marker in output for marker in failure),output
    driver.act("source-tests-open");records=driver.act("source-tests-debug-records")
    assert "Retained test debug sessions (2)" in records and f"process exit {expected_exit}" in records,records
    assert not (root/"sibling-ran.txt").exists(),"Filtered Debug widened to the sibling test"
    assert driver.act("editor-is-retained",path=path)
    assert driver.act("editor-size",path=path)==size
    assert driver.act("construction-source",path=path)==source
    assert (root/path).read_text()==source
    assert not driver.act("debug-diagnostics")["errors"]
    print("PASS source-test Debug UI: source gutter, selected family, body breakpoint, locals, retained link, Stop, selected completion without sibling, unchanged editor/geometry/disk; process-only outcomes")

if __name__=="__main__":main()
</ui:copy>

<ui:file path="scripts/test-source-tests-browser.py"><ui:paste select="#source-tests-browser-setup"/><ui:paste select="#source-tests-browser-run"/><ui:paste select="#source-tests-browser-retention"/><ui:paste select="#source-tests-browser-debug-flow"/></ui:file>
## Focused verification receipt

On the fresh engine with dedicated `start_test` admission, both `--debug` and
`--debug --captured` passed in Chromium against isolated workspaces. Each flow
opened the source-adjacent gutter candidate, selected its exact pytest family,
stopped at the existing user body breakpoint, read locals and a watch value of
41, reopened the retained debugger link, and stopped the first session. A fresh
second choice completed with process exit 0 while its sibling sentinel remained
absent. The authored flow used `test_doc.md` and mapped runtime frames through
its construction. Both retained the editor, exact selection/scroll across the
popup roundtrip, dimensions, source text and disk bytes, with no page errors.
These observations establish process behavior, not collected test verdicts.

The original no-flag Run witness also passed after enforcing saved-source
execution: candidate reads remain available for a dirty draft, Run stays
disabled with an explicit Save notice, and the earlier run remains readable.
TypeScript checking and 110 focused checks passed across source-test model/view,
debugger hook/options, host registry and API client. Physical keyboard/pointer,
assistive technology, other browser engines and unsupported language providers
were not exercised by these checks. Python pytest availability does not close
the remaining provider breadth in the canonical parity contract.

</ui:doc>
