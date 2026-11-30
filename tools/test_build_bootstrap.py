"""Exercise MSVC discovery and fresh output setup without running a compiler."""
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class BootstrapTests(unittest.TestCase):
    def fixture(self, base):
        project = Path(base) / 'source tree on another drive'
        (project / 'tools').mkdir(parents=True)
        shutil.copyfile(ROOT / 'tools/msvc.cmd', project / 'tools/msvc.cmd')
        toolchain = Path(base) / 'custom compiler tools'
        toolchain.mkdir()
        # Discovery checks existence only. These files are never executed.
        (toolchain / 'cl.exe').touch()
        (toolchain / 'lib.exe').touch()
        env = {name.upper(): value for name, value in os.environ.items()}
        for name in ('DTI_VCVARS64', 'VSCMD_ARG_TGT_ARCH'):
            env.pop(name, None)
        env['PATH'] = str(toolchain) + os.pathsep + str(Path(env['SYSTEMROOT']) / 'System32')
        runner = project / 'probe.cmd'
        runner.write_text('@echo off\nsetlocal\ncall "%~dp0tools\\msvc.cmd"\nexit /b %errorlevel%\n')
        return project, toolchain, env, runner

    def run_helper(self, runner, env):
        return subprocess.run([env['COMSPEC'], '/d', '/c', str(runner)], env=env,
                              cwd=ROOT, text=True, capture_output=True)

    def test_existing_x64_prompt_creates_fresh_output_directories(self):
        with tempfile.TemporaryDirectory(prefix='dti portable ') as base:
            project, _, env, runner = self.fixture(base)
            env['VSCMD_ARG_TGT_ARCH'] = 'x64'
            result = self.run_helper(runner, env)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertTrue((project / 'build').is_dir())
            self.assertTrue((project / 'dist').is_dir())

    def test_manual_toolchain_path_with_spaces_initializes_environment(self):
        with tempfile.TemporaryDirectory(prefix='dti portable ') as base:
            project, _, env, runner = self.fixture(base)
            vcvars = Path(base) / 'manual VS edition' / 'vcvars64.bat'
            vcvars.parent.mkdir()
            vcvars.write_text('@echo off\nset "VSCMD_ARG_TGT_ARCH=x64"\nexit /b 0\n')
            env['DTI_VCVARS64'] = str(vcvars)
            result = self.run_helper(runner, env)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertTrue((project / 'build').is_dir())
            self.assertTrue((project / 'dist').is_dir())

    def test_invalid_manual_toolchain_fails_with_actionable_error(self):
        with tempfile.TemporaryDirectory(prefix='dti portable ') as base:
            project, _, env, runner = self.fixture(base)
            env['DTI_VCVARS64'] = str(Path(base) / 'missing vcvars64.bat')
            result = self.run_helper(runner, env)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('DTI_VCVARS64', result.stderr)
            self.assertFalse((project / 'build').exists())

    def test_missing_toolchain_explains_setup_without_creating_output(self):
        with tempfile.TemporaryDirectory(prefix='dti portable ') as base:
            project, _, env, runner = self.fixture(base)
            env['PROGRAMFILES(X86)'] = str(Path(base) / 'no visual studio installed')
            result = self.run_helper(runner, env)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('x64 MSVC toolchain and Windows SDK', result.stderr)
            self.assertIn('DTI_VCVARS64', result.stderr)
            self.assertFalse((project / 'dist').exists())


if __name__ == '__main__':
    unittest.main(verbosity=2)
