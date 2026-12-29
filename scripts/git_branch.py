"""
PlatformIO pre-build script: inject git branch and short SHA into
CROSSPOINT_VERSION for development environments.

Results in a version string like:  1.1.0-dev-feat-kosync-xpath-05c6cf8
Release environments are unaffected; they set CROSSPOINT_VERSION in the ini.

The Kaft builds (KAFT_ENVS) use [kaft] version instead:
  0.1.0                     release build (KAFT_RELEASE=1)
  0.1.0-dev.1735-65ef328+   any other build
"""

import configparser
import os
import subprocess
import sys


# Readers with a touch screen and PSRAM, which Kaft needs.
KAFT_ENVS = ('metalio_eink4_plus', 'x4pro', 'metalio_eink4', 'eego_a4', 'papermono', 'picco', 'sticky',
             'metalio_eink4_plus_lab', 'x4pro_lab')


def warn(msg):
    print(f'WARNING [git_branch.py]: {msg}', file=sys.stderr)


def run_git_value(project_dir, args, label):
    try:
        value = subprocess.check_output(
            ['git', *args],
            text=True, stderr=subprocess.PIPE, cwd=project_dir
        ).strip()
        # Strip characters that would break a C string literal
        return ''.join(c for c in value if c not in '"\\')
    except FileNotFoundError:
        warn(f'git not found on PATH; {label} suffix will be "unknown"')
        return 'unknown'
    except subprocess.CalledProcessError as e:
        warn(
            f'git command failed (exit {e.returncode}): '
            f'{e.stderr.strip()}; {label} suffix will be "unknown"'
        )
        return 'unknown'
    except OSError as e:
        warn(
            f'OS error reading git {label}: {e}; '
            f'{label} suffix will be "unknown"'
        )
        return 'unknown'
    except Exception as e:  # pylint: disable=broad-exception-caught
        warn(
            f'Unexpected error reading git {label}: {e}; '
            f'{label} suffix will be "unknown"'
        )
        return 'unknown'


def get_git_branch(project_dir):
    branch = run_git_value(
        project_dir, ['rev-parse', '--abbrev-ref', 'HEAD'], 'branch'
    )
    # Detached HEAD has no branch name.
    if branch == 'HEAD':
        return 'detached'
    return branch


def get_git_short_sha(project_dir):
    return run_git_value(
        project_dir, ['rev-parse', '--short', 'HEAD'], 'short SHA'
    )


def get_ini_version(project_dir, section):
    ini_path = os.path.join(project_dir, 'platformio.ini')
    if not os.path.isfile(ini_path):
        warn(f'platformio.ini not found at {ini_path}; version will be "0.0.0"')
        return '0.0.0'
    config = configparser.ConfigParser()
    config.read(ini_path, encoding='utf-8')
    if not config.has_option(section, 'version'):
        warn(f'No [{section}] version in platformio.ini; version will be "0.0.0"')
        return '0.0.0'
    return config.get(section, 'version')


def inject_version(env):
    # Only applies to development environments; release envs set the
    # version via build_flags in platformio.ini and are unaffected.
    kaft = env['PIOENV'] in KAFT_ENVS
    if not kaft and env['PIOENV'] not in ('default', 'ws397', 'x4c', 'onepage'):
        return

    project_dir = env['PROJECT_DIR']
    short_sha = get_git_short_sha(project_dir)
    if kaft:
        kaft_version = get_ini_version(project_dir, 'kaft')
        if os.environ.get('KAFT_RELEASE') == '1':
            # Release build (.github/workflows/kaft-release.yml): the plain
            # version, which matches the release tag.
            version_string = kaft_version
        else:
            # Build number: the commit count goes up with every commit, and
            # "+" marks a build with uncommitted changes.
            count = run_git_value(project_dir, ['rev-list', '--count', 'HEAD'], 'commit count')
            dirty = run_git_value(project_dir, ['status', '--porcelain', '--untracked-files=no'], 'status')
            version_string = f'{kaft_version}-dev.{count}-{short_sha}{"+" if dirty else ""}'
    else:
        base_version = get_ini_version(project_dir, 'crosspoint')
        branch = get_git_branch(project_dir)
        version_string = f'{base_version}-dev-{branch}-{short_sha}'

    def add_version(build_env, node):
        # Only these translation units depend on Git metadata. Keep library and
        # reader objects reusable when the branch or commit changes.
        if b'CROSSPOINT_VERSION' not in node.srcnode().get_contents():
            return node
        version_env = build_env.Clone()
        version_env.Append(CPPDEFINES=[('CROSSPOINT_VERSION', f'\\"{version_string}\\"')])
        # One node, not a NodeList, so later middlewares can read it.
        return version_env.Object(node)[0]

    env.AddBuildMiddleware(add_version)
    print(f'CrossPoint build version: {version_string}')


# PlatformIO/SCons entry point — Import and env are SCons builtins injected at runtime.
# When run directly with Python (e.g. for validation), a lightweight fake env is used
# so the git/version logic can be exercised without a full build.
try:
    Import('env')           # noqa: F821  # type: ignore[name-defined]
    inject_version(env)     # noqa: F821  # type: ignore[name-defined]
except NameError:
    class _Env(dict):
        def AddBuildMiddleware(self, _):
            # Validation mode only reports the computed version.
            return None

    _project_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    inject_version(_Env({'PIOENV': 'default', 'PROJECT_DIR': _project_dir}))
