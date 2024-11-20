import os
import subprocess
import json
import time


def run_test():
    """Executes the performance test script and measures its execution time.

    Reads 'angle_version' from 'bundle_info.json' if available and passes it
    to the test script.
    """

    angle_version_arg = ""
    bundle_info_path = "bundle_info.json"
    if os.path.exists(bundle_info_path):
        try:
            with open(bundle_info_path, 'r') as f:
                bundle_info = json.load(f)
                angle_version = bundle_info.get("bundle_version_id")
                if angle_version:
                    angle_version_arg = f"--angle-version=\"{angle_version}\" "
            print(f"angle_version_arg: {angle_version_arg}")

        except (json.JSONDecodeError, KeyError) as e:
            print(f"Warning: Failed to read angle_version from {bundle_info_path}: {e}")
    else:
        print(f"unable to find bundle_info.json")

    start_time = time.time()

    try:
        test_command = (f"python3 src/tests/restricted_traces/restricted_trace_perf.py "
                        f"--fixedtime 5 "
                        f"--custom-throttling-temp 40 --min-battery-level 50 "
                        f"--output-tag onscreen.20241107 --loop-count 5 "
                        f"--build-dir out/AndroidPerformance "
                        f"{angle_version_arg}")

        subprocess.run(test_command, shell=True, check=True)

    except subprocess.CalledProcessError as e:
        print(f"Error executing command: {e}")

    finally:
        end_time = time.time()
        execution_time = end_time - start_time
        print(f"Test execution time: {execution_time:.2f} seconds")


if __name__ == "__main__":
    run_test()
