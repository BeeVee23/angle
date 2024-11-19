#!/usr/bin/python3
#
# Copyright 2023 The ANGLE Project Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
# angle_trace_bundle.py:
#   Makes a zip bundle allowing to run angle traces, similarly to mb.py but
#    - trims most of the dependencies
#    - includes list_traces.sh and run_trace.sh (see --trace-name)
#    - lib.unstripped only included if --include-unstripped-libs
#    - does not depend on vpython
#    - just adds files to the zip instead of "isolate remap" with a temp dir
#
#  Example usage:
#    % gn args out/Android  # angle_restricted_traces=["among_us"]
#    (note: explicit build isn't necessary as it is invoked by mb isolate this script runs)
#    % scripts/angle_trace_bundle.py out/Android angle_trace.zip --trace-name=among_us
#
#    (transfer the zip elsewhere)
#    % unzip angle_trace.zip -d angle_trace
#    % angle_trace/list_traces.sh
#    % angle_trace/run_trace.sh  # only included if --trace-name, runs that trace

import argparse
import json
import logging
import os
import subprocess
import sys
import time
import zipfile
from datetime import datetime
from collections import namedtuple

Result = namedtuple('Result', ['stdout', 'stderr', 'time'])

# {gn_dir}/angle_trace_tests has vpython in wrapper shebangs, call our runner directly
RUN_TESTS_TEMPLATE = r'''#!/bin/bash
cd "$(dirname "$0")"
python3 src/tests/angle_android_test_runner.py gtest --suite=angle_trace_tests --output-directory={gn_dir} "$@"
'''

LIST_TRACES_TEMPLATE = r'''#!/bin/bash
cd "$(dirname "$0")"
./_run_tests.sh --list-tests
'''

RUN_TRACE_TEMPLATE = r'''#!/bin/bash
cd "$(dirname "$0")"
./_run_tests.sh --filter='TraceTest.{trace_name}' --verbose --fixed-test-time-with-warmup 10
'''


RUN_PERFORMANCE_TESTS_TEMPLATE = """
import os
import json
import subprocess
from datetime import datetime

def run_test():
    angle_version_arg = ''
    bundle_info_path = 'bundle_info.json'
    with open(bundle_info_path, 'r') as f:
        bundle_info = json.load(f)
        angle_version = bundle_info.get('bundle_version')
        if angle_version:
            angle_version_arg = f'--angle-version=\\"{angle_version}\\" '

    current_date = datetime.now().strftime('%Y%m%d')

    test_command = [
        'python3',
        'src/tests/restricted_traces/restricted_trace_perf.py',
        '--fixedtime', '5',
        '--custom-throttling-temp', '40',
        '--min-battery-level', '50',
        '--output-tag', f'onscreen.{current_date}',
        '--loop-count', '5',
        '--build-dir', 'out/AndroidPerformance'
    ]
    if angle_version_arg:
        test_command.append(angle_version_arg)

    subprocess.run(test_command, check=True)


if __name__ == '__main__':
    run_test()
"""


def get_gn_args(gn_dir):
    args_path = os.path.join(gn_dir, "args.gn")
    with open(args_path, "r") as f:
        gn_args = f.read()

    logging.warning(
        f"Including the content of {args_path} in the bundle. This file may contain sensitive information."
    )
    logging.warning(f"Contents of {args_path}:\n{gn_args}")

    return gn_args


def get_angle_version() -> str:
    """Retrieves the current ANGLE version and optionally appends the origin/main version."""

    try:
        angle_version = subprocess.check_output(['git', 'rev-parse', 'HEAD'],
                                                universal_newlines=True).strip()
        origin_main_version = subprocess.check_output(['git', 'rev-parse', 'origin/main'],
                                                      universal_newlines=True).strip()
        if origin_main_version != angle_version:
            angle_version += f' (origin/main {origin_main_version})'
        print(f'angle_version: {angle_version}')
        return angle_version
    except subprocess.CalledProcessError as e:
        raise RuntimeError(f"Git command failed with error (code {e.returncode}): {e.output}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('gn_dir', help='path to GN. (e.g. out/Android)')
    parser.add_argument('output_zip_file', help='output zip file')
    parser.add_argument(
        '--include-unstripped-libs', action='store_true', help='include lib.unstripped')
    parser.add_argument('--trace-name', help='trace to run from run_script.sh')
    args, _ = parser.parse_known_args()

    gn_dir = os.path.join(os.path.normpath(args.gn_dir), '')
    assert os.path.sep == '/' and gn_dir.endswith('/')
    assert gn_dir[0] not in ('.', '/')  # expecting relative to angle root

    subprocess.check_call([
        'python3', 'tools/mb/mb.py', 'isolate', gn_dir, 'angle_trace_perf_tests', '-i',
        'infra/specs/gn_isolate_map.pyl'
    ])

    with open(os.path.join(args.gn_dir, 'angle_trace_perf_tests.isolate')) as f:
        isolate_file_paths = json.load(f)['variables']['files']

    skipped_prefixes = [
        'build/',
        'src/tests/run_perf_tests.py',  # won't work as it depends on catapult
        'third_party/catapult/',
        'third_party/colorama/',
        'third_party/jdk/',
        'third_party/jinja2/',
        'third_party/logdog/',
        'third_party/r8/',
        'third_party/requests/',
        os.path.join(gn_dir, 'lib.java/'),
        os.path.join(gn_dir, 'obj/'),
    ]

    if not args.include_unstripped_libs:
        skipped_prefixes.append(os.path.join(gn_dir, 'lib.unstripped/'))

    bundle_info = {
        'bundle_version': get_angle_version(),
        'build_date': datetime.now().strftime('%Y-%m-%d %H:%M:%S'),
        'gn_dir': args.gn_dir,
        'gn_args': get_gn_args(args.gn_dir),
        'trace_name': args.trace_name if args.trace_name else 'None',
        'included_unstripped_libs': args.include_unstripped_libs
    }

    with zipfile.ZipFile(args.output_zip_file, 'w', zipfile.ZIP_DEFLATED, allowZip64=True) as fzip:
        fzip.writestr('bundle_info.json', json.dumps(bundle_info, indent=4))
        fzip.writestr('run_performance_tests.py', RUN_PERFORMANCE_TESTS_TEMPLATE)

        for fn in isolate_file_paths:
            path = os.path.normpath(os.path.join(gn_dir, fn))
            if any(path.startswith(p) for p in skipped_prefixes):
                continue

            fzip.write(path)

        def addScript(path_in_zip, contents):
            # Creates a script directly inside the zip file
            info = zipfile.ZipInfo(path_in_zip)
            info.external_attr = 0o755 << 16  # unnecessarily obscure way to chmod 755...
            fzip.writestr(info, contents)

        addScript('_run_tests.sh', RUN_TESTS_TEMPLATE.format(gn_dir=gn_dir))
        addScript('list_traces.sh', LIST_TRACES_TEMPLATE.format(gn_dir=gn_dir))

        if args.trace_name:
            addScript('run_trace.sh',
                      RUN_TRACE_TEMPLATE.format(gn_dir=gn_dir, trace_name=args.trace_name))

    return 0


if __name__ == '__main__':
    sys.exit(main())
