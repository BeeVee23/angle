import os
import subprocess
import time


def run_test():
    """Executes the performance test script and measures its execution time."""

    start_time = time.time()

    try:
        test_command = ("python3 src/tests/restricted_traces/restricted_trace_perf.py "
                        "--fixedtime 5 "
                        "--custom-throttling-temp=40 --min-battery-level 50 "
                        "--output-tag onscreen.20241107 --loop-count 5 "
                        "--build-dir out/AndroidPerformance")
        subprocess.run(test_command, shell=True, check=True)

    except subprocess.CalledProcessError as e:
        print(f"Error executing command: {e}")

    finally:
        end_time = time.time()
        execution_time = end_time - start_time
        print(f"Test execution time: {execution_time:.2f} seconds")


if __name__ == "__main__":
    run_test()
