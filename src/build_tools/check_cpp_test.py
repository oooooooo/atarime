# -*- coding: utf-8 -*-
"""Runs check_cpp.py with the real Clang tools on a small repository.

  % python3 src/build_tools/check_cpp_test.py

This test is not a Bazel target because it downloads the Clang tools with uv.
"""

import pathlib
import shutil
import subprocess
import tempfile
import unittest

_SCRIPT = pathlib.Path(__file__).resolve().with_name('check_cpp.py')
_ROOT = _SCRIPT.parents[2]

_BAD_FORMAT = 'int  Add(int a,int b) { return a + b; }\n'
_BUG = 'int Read(int* p) { return p ? 0 : *p; }\n'


class CheckCppTest(unittest.TestCase):

  def setUp(self):
    super().setUp()
    temp_dir = tempfile.TemporaryDirectory()
    self.addCleanup(temp_dir.cleanup)
    self.repo = pathlib.Path(temp_dir.name) / 'repo'
    self.repo.mkdir()
    for name in ('.clang-format', '.clang-tidy'):
      if (_ROOT / name).exists():
        shutil.copy(_ROOT / name, self.repo)
    # Stands in for Bazel, which has no header to generate here.
    self.bazel = self._Write('../bazelisk', '#!/bin/sh\nexit 0\n')
    self.bazel.chmod(0o755)

    self._Write('src/base/a.cc', '// Mozc\n' + _BAD_FORMAT + _BUG)
    self._Git('init', '--quiet')
    self._Git('add', '.')
    self._Git(
        '-c', 'user.name=t', '-c', 'user.email=t@example.com', 'commit',
        '--quiet', '--message=Mozc')
    self._Git('update-ref', 'refs/remotes/upstream/master', 'HEAD')

  def _Git(self, *args):
    subprocess.run(['git', *args], cwd=self.repo, check=True)

  def _Write(self, path, text):
    file = self.repo / path
    file.parent.mkdir(parents=True, exist_ok=True)
    file.write_text(text, encoding='utf-8')
    return file

  def _Append(self, text):
    with open(self.repo / 'src/base/a.cc', 'a', encoding='utf-8') as f:
      f.write(text)

  def _Check(self):
    return subprocess.run(
        ['uv', 'run', '--quiet', _SCRIPT, '--bazel', self.bazel],
        cwd=self.repo, capture_output=True, text=True, check=False)

  def test_accepts_good_change_next_to_bad_lines_of_mozc(self):
    self._Append('\nint Zero() { return 0; }\n')
    result = self._Check()
    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

  def test_reports_bad_format_without_fixing_it(self):
    # The diff tools that the user set must not hide the changed lines.
    self._Git('config', 'diff.external', 'true')
    self._Git('config', 'diff.hide.textconv', 'true')
    self._Write('.git/info/attributes', '*.cc diff=hide\n')
    self._Append('\nint  Zero( ) { return 0; }\n')
    before = (self.repo / 'src/base/a.cc').read_text(encoding='utf-8')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertIn('+int Zero() { return 0; }', result.stdout)
    self.assertNotIn('+int Add', result.stdout)
    self.assertEqual(
        (self.repo / 'src/base/a.cc').read_text(encoding='utf-8'), before)

  def test_reports_bug(self):
    self._Write('src/base/b.cc', _BUG)
    self._Git('add', '.')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertIn('src/base/b.cc:1:', result.stdout)
    self.assertIn('clang-analyzer-core.NullDereference', result.stdout)
    self.assertNotIn('a.cc', result.stdout)

  def test_reports_bug_in_header_that_no_source_includes(self):
    self._Write('src/base/b.h', 'inline ' + _BUG)
    self._Git('add', '.')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertIn('src/base/b.h:1:', result.stdout)

  def test_reports_code_that_cannot_be_analyzed(self):
    self._Write('src/base/b.cc', '#include "base/missing.h"\n')
    self._Git('add', '.')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertIn("'base/missing.h' file not found", result.stdout)

  def test_checks_only_format_of_windows_code(self):
    self._Write('src/win32/b.cc', '#include <windows.h>\n' + _BAD_FORMAT)
    self._Git('add', '.')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertIn('+int Add(int a, int b)', result.stdout)
    self.assertNotIn('file not found', result.stdout)

  def test_checks_only_format_of_macos_code(self):
    self._Write('src/mac/b.h', '#import <Cocoa/Cocoa.h>\n' + _BAD_FORMAT)
    self._Git('add', '.')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertIn('+int Add(int a, int b)', result.stdout)
    self.assertNotIn('file not found', result.stdout)

  def test_tells_that_headers_cannot_be_generated(self):
    self.bazel.write_text('#!/bin/sh\necho no network >&2\nexit 1\n')
    self._Append('\nint Zero() { return 0; }\n')
    result = self._Check()
    self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
    self.assertRegex(result.stderr, r'^check_cpp: .*no network\n$')


if __name__ == '__main__':
  unittest.main()
