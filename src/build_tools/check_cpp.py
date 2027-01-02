# /// script
# requires-python = ">=3.12"
# dependencies = ["clang-format==23.1.8", "clang-tidy==23.1.8"]
# ///
"""Checks the C++ lines that this fork changed from Mozc.

  % uv run src/build_tools/check_cpp.py

clang-format checks all of them. clang-tidy checks the code that compiles on
Linux, where this runs, so it skips the code for Windows and macOS.
"""

import argparse
import concurrent.futures
import json
import os
import pathlib
import re
import subprocess
import sys

_UPSTREAM = 'upstream/master'
_NOT_ON_LINUX = ('src/win32/', 'src/gui/', 'src/mac/')
# The same as compiler_gcc_like in src/.bazelrc.
_COMPILER_FLAGS = ('-xc++', '-std=c++20', '-funsigned-char')
_EXTERNAL_INCLUDES = (
    '+http_archive+llama_cpp/ggml/include',
    '+http_archive+llama_cpp/include',
    'abseil-cpp+',
    'googletest+/googlemock/include',
    'googletest+/googletest/include',
    'protobuf+',
    'protobuf+/src',
    'protobuf+/third_party/utf8_range',
)
# clang-tidy can take 1 GB for a file.
_MAX_JOBS = max(1, (os.cpu_count() or 1) // 4)


class CheckError(Exception):
  """The check could not run."""


def _Run(args, **kwargs):
  result = subprocess.run(
      args, capture_output=True, text=True, check=False, **kwargs)
  if result.returncode != 0:
    raise CheckError(f'{args[0]} failed: {result.stderr.strip()}')
  return result.stdout


def _GetDiff(root):
  """Returns the changes from Mozc, including the uncommitted ones."""
  base = _Run(['git', 'merge-base', 'HEAD', _UPSTREAM], cwd=root).strip()
  # The explicit options keep the format independent of the user's settings.
  return _Run([
      'git', 'diff', '--no-ext-diff', '--no-textconv', '--no-color',
      '--src-prefix=a/', '--dst-prefix=b/', '--unified=0', base, '--', '*.cc',
      '*.h'
  ], cwd=root)


def _CheckFormat(root, diff):
  result = subprocess.run(
      ['clang-format-diff.py', '-p1'],
      cwd=root, input=diff, capture_output=True, text=True, check=False)
  if result.stderr:
    raise CheckError(f'clang-format failed: {result.stderr.strip()}')
  print(result.stdout, end='')
  return result.returncode == 0


def _GetChangedLines(diff):
  """Returns {path: [[first line, last line], ...]} of the added lines."""
  changed = {}
  path = None
  for line in diff.splitlines():
    if line.startswith('+++ b/'):
      path = line.removeprefix('+++ b/')
    elif match := re.match(r'@@ -\S+ \+(\d+)(?:,(\d+))? @@', line):
      first = int(match[1])
      count = int(match[2] or 1)
      if count:
        changed.setdefault(path, []).append([first, first + count - 1])
  return changed


def _GenerateHeaders(root, files, bazel):
  """Generates the headers that the files include, e.g. *.pb.h."""
  folders = {pathlib.Path(f).parent.relative_to('src') for f in files}
  _Run([
      bazel, 'build', '--noshow_progress', '--ui_event_filters=error',
      '--output_groups=compilation_prerequisites_INTERNAL_',
      *sorted(f'//{folder}:all' for folder in folders)
  ], cwd=root / 'src')


def _CheckBugs(root, diff, bazel):
  changed = {
      path: lines for path, lines in _GetChangedLines(diff).items()
      if not path.startswith(_NOT_ON_LINUX)
  }
  if not changed:
    return True
  _GenerateHeaders(root, changed, bazel)

  src = root / 'src'
  line_filter = json.dumps(
      [{'name': path, 'lines': lines} for path, lines in changed.items()])
  flags = [*_COMPILER_FLAGS, f'-I{src}', f'-I{src}/bazel-bin']
  for include in _EXTERNAL_INCLUDES:
    flags += ['-isystem', f'{src}/bazel-src/external/{include}']

  def Check(path):
    # The analyzer does not finish in 10 minutes for session_test.cc.
    checks = '-clang-analyzer-*' if path.endswith('_test.cc') else ''
    return subprocess.run(
        ['clang-tidy', '--quiet', f'--checks={checks}',
         f'--line-filter={line_filter}', root / path, '--', *flags],
        cwd=root, capture_output=True, text=True, check=False)

  with concurrent.futures.ThreadPoolExecutor(_MAX_JOBS) as executor:
    results = list(executor.map(Check, changed))
  for result in results:
    if result.returncode != 0:
      print(result.stdout + result.stderr, end='')
  return all(result.returncode == 0 for result in results)


def main():
  parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
  parser.add_argument(
      '--bazel', default='bazelisk', help='path to bazelisk')
  args = parser.parse_args()
  root = pathlib.Path(_Run(['git', 'rev-parse', '--show-toplevel']).strip())
  diff = _GetDiff(root)
  is_format_good = _CheckFormat(root, diff)
  has_no_bug = _CheckBugs(root, diff, args.bazel)
  return 0 if is_format_good and has_no_bug else 1


if __name__ == '__main__':
  try:
    sys.exit(main())
  except (CheckError, OSError) as e:
    sys.exit(f'check_cpp: cannot check: {e}')
