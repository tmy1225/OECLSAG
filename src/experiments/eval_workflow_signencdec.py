#!/usr/bin/env python3
"""
Monero ring signature evaluation workflow
Automates testing across different ring sizes: 16, 24, 32, 48
"""

import subprocess
import time
import signal
import sys
import os
from pathlib import Path
import json


class EvaluationWorkflow:
    def __init__(self):
        self.python = "/home/jwyjohn/miniconda3/envs/clsagobf/bin/python"
        self.ring_sizes = [16, 24, 32, 48]
        # self.ring_sizes = [16]
        self.current_env_process = None
        self.results = {}

        # Script paths
        self.change_ring_script = "change_ring_size.py"
        self.setup_env_script = "set_up_env_signencdec.py"
        self.cold_signing_script = "cold_signing.py"

        # Results directory
        self.results_dir = Path("evaluation_results")
        self.results_dir.mkdir(exist_ok=True)

    def signal_handler(self, signum, frame):
        """Handle Ctrl+C gracefully"""
        print("\nReceived interrupt signal...")
        self.cleanup()
        sys.exit(0)

    def cleanup(self):
        """Clean up running processes"""
        if self.current_env_process and self.current_env_process.poll() is None:
            print("Stopping environment setup...")
            try:
                self.current_env_process.terminate()
                self.current_env_process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                print("Force killing environment process...")
                self.current_env_process.kill()
                self.current_env_process.wait()
            except Exception as e:
                print(f"Error stopping environment: {e}")

        # Kill all monero processes
        self.kill_all_monero_processes()

    def kill_all_monero_processes(self):
        """Find and kill all monero-related processes"""
        print("Searching for and killing all monero processes...")

        try:
            # Get all processes containing "monero"
            result = subprocess.run(
                ["ps", "aux"], capture_output=True, text=True, check=True
            )

            monero_pids = []
            lines = result.stdout.split("\n")

            for line in lines:
                if "release" in line.lower() and "grep" not in line:
                    # Extract PID (second column)
                    parts = line.split()
                    if len(parts) >= 2:
                        try:
                            pid = int(parts[1])
                            monero_pids.append(pid)
                            print(
                                f"Found monero process: PID {pid} - {' '.join(parts[10:])}"
                            )
                        except ValueError:
                            continue

            if monero_pids:
                print(f"Killing {len(monero_pids)} monero processes...")
                for pid in monero_pids:
                    try:
                        subprocess.run(["kill", "-9", str(pid)], check=True)
                        print(f"Killed process {pid}")
                    except subprocess.CalledProcessError:
                        print(f"Failed to kill process {pid} (may already be dead)")
                    except Exception as e:
                        print(f"Error killing process {pid}: {e}")

                # Verify cleanup
                time.sleep(2)
                result = subprocess.run(
                    ["ps", "aux"], capture_output=True, text=True, check=True
                )
                remaining = [
                    line
                    for line in result.stdout.split("\n")
                    if "monero" in line.lower() and "grep" not in line
                ]

                if remaining:
                    print(f"Warning: {len(remaining)} monero processes still running")
                    for line in remaining:
                        print(f"  {line}")
                else:
                    print("All monero processes successfully killed")
            else:
                print("No monero processes found")

        except subprocess.CalledProcessError as e:
            print(f"Error searching for monero processes: {e}")
        except Exception as e:
            print(f"Unexpected error during process cleanup: {e}")

    def run_command(self, cmd, description, timeout=None, capture_output=True):
        """Run a command with error handling"""
        print(f"\n{description}...")
        print(f"Command: {' '.join(cmd)}")

        try:
            if capture_output:
                result = subprocess.run(
                    cmd, check=True, capture_output=True, text=True, timeout=timeout
                )
                if result.stdout:
                    print(f"Output: {result.stdout}")
                return result
            else:
                # For long-running processes
                process = subprocess.Popen(cmd)
                return process

        except subprocess.CalledProcessError as e:
            print(f"Error in {description}: {e}")
            if hasattr(e, "stderr") and e.stderr:
                print(f"Error output: {e.stderr}")
            raise
        except subprocess.TimeoutExpired as e:
            print(f"Timeout in {description}: {e}")
            raise
        except Exception as e:
            print(f"Unexpected error in {description}: {e}")
            raise

    def modify_ring_size(self, ring_size):
        """Modify ring size in change_ring_size.py and run it"""
        print(f"\n{'='*60}")
        print(f"CONFIGURING RING SIZE: {ring_size}")
        print(f"{'='*60}")

        # Read the change_ring_size.py file
        cmd = [self.python, self.change_ring_script, str(ring_size)]
        self.run_command(
            cmd,
            f"Building project with ring size {ring_size}",
            timeout=600,  # 10 minutes timeout for compilation
        )

    def start_environment(self):
        """Start the test environment"""
        print(f"\n{'='*60}")
        print("STARTING TEST ENVIRONMENT")
        print(f"{'='*60}")

        cmd = [self.python, self.setup_env_script]
        self.current_env_process = self.run_command(
            cmd, "Starting Monero test environment", capture_output=False
        )

        # Wait for environment to be ready
        print("Waiting for environment to initialize...")
        time.sleep(10)  # Give enough time for all services to start

        # Check if process is still running
        if self.current_env_process.poll() is not None:
            raise RuntimeError("Environment setup process exited unexpectedly")

        print("Environment is ready!")

    def run_benchmark(self, ring_size):
        """Run the cold signing benchmark"""
        print(f"\n{'='*60}")
        print(f"RUNNING BENCHMARK FOR RING SIZE {ring_size}")
        print(f"{'='*60}")

        cmd = [self.python, self.cold_signing_script]
        result = self.run_command(
            cmd,
            f"Running cold signing benchmark (ring size {ring_size})",
            timeout=1800,  # 30 minutes timeout for benchmark
        )

        # Check if result file was created
        result_file = f"result_ring{ring_size}.json"
        if os.path.exists(result_file):
            with open(result_file, "r") as f:
                benchmark_data = json.load(f)

            self.results[ring_size] = benchmark_data
            print(f"Benchmark completed. TPS: {benchmark_data.get('tps', 'N/A')}")

            # Move result file to results directory
            new_path = self.results_dir / result_file
            os.rename(result_file, new_path)
            print(f"Results saved to {new_path}")
        else:
            print(f"Warning: Result file {result_file} not found")

    def stop_environment(self):
        """Stop the test environment"""
        print(f"\n{'='*60}")
        print("STOPPING TEST ENVIRONMENT")
        print(f"{'='*60}")

        self.cleanup()
        self.current_env_process = None

        # Wait a bit for cleanup
        time.sleep(5)

    def save_summary_results(self):
        """Save summary of all results"""
        summary_file = self.results_dir / "eval_summary_signdec.json"

        summary = {
            "ring_sizes_tested": self.ring_sizes,
            "results": self.results,
            "timestamp": time.strftime("%Y-%m-%d %H:%M:%S"),
        }

        with open(summary_file, "w") as f:
            json.dump(summary, f, indent=2)

        print(f"\nSummary saved to {summary_file}")

        # Print summary to console
        print(f"\n{'='*60}")
        print("EVALUATION SUMMARY")
        print(f"{'='*60}")

        for ring_size in self.ring_sizes:
            if ring_size in self.results:
                tps = self.results[ring_size].get("tps", "N/A")
                print(
                    f"Ring Size {ring_size:2d}: {tps:.4f} TPS"
                    if isinstance(tps, (int, float))
                    else f"Ring Size {ring_size:2d}: {tps}"
                )
            else:
                print(f"Ring Size {ring_size:2d}: Failed")

    def run_evaluation(self):
        """Run the complete evaluation workflow"""
        # Set up signal handler
        signal.signal(signal.SIGINT, self.signal_handler)

        print("Starting Monero Ring Signature Evaluation")
        print(f"Testing ring sizes: {self.ring_sizes}")
        print(f"Results will be saved to: {self.results_dir}")

        start_time = time.time()

        try:
            for i, ring_size in enumerate(self.ring_sizes):
                print(f"\n{'#'*80}")
                print(f"EVALUATION {i+1}/{len(self.ring_sizes)}: RING SIZE {ring_size}")
                print(f"{'#'*80}")

                try:
                    # Step 1: Modify ring size and rebuild
                    self.modify_ring_size(ring_size)
                    input(f"Build success. Enter to continue.")

                    # Step 2: Start environment
                    self.start_environment()
                    input(f"Ring size = {ring_size} Enter to continue.")

                    # Step 3: Run benchmark
                    self.run_benchmark(ring_size)

                    # Step 4: Stop environment
                    self.stop_environment()

                    print(f"\nCompleted evaluation for ring size {ring_size}")

                except Exception as e:
                    print(f"\nError during evaluation of ring size {ring_size}: {e}")
                    self.stop_environment()  # Ensure cleanup

                    # Ask user if they want to continue
                    try:
                        response = (
                            input(f"\nContinue with remaining ring sizes? (y/n): ")
                            .strip()
                            .lower()
                        )
                        if response != "y":
                            break
                    except KeyboardInterrupt:
                        break

            # Save summary results
            self.save_summary_results()

        except KeyboardInterrupt:
            print("\nEvaluation interrupted by user")
        except Exception as e:
            print(f"\nUnexpected error during evaluation: {e}")
        finally:
            self.cleanup()

            # Final cleanup - ensure all monero processes are killed
            print("\nPerforming final cleanup...")
            self.kill_all_monero_processes()

        end_time = time.time()
        duration = end_time - start_time
        print(f"\nTotal evaluation time: {duration/60:.1f} minutes")


def main():
    """Main entry point"""
    # Check if required files exist
    required_files = ["change_ring_size.py", "set_up_env_signencdec.py", "cold_signing.py"]
    missing_files = [f for f in required_files if not os.path.exists(f)]

    if missing_files:
        print(f"Error: Missing required files: {missing_files}")
        sys.exit(1)

    # Check if python path exists
    python_path = "/home/jwyjohn/miniconda3/envs/clsagobf/bin/python"
    if not os.path.exists(python_path):
        print(f"Error: Python interpreter not found at {python_path}")
        sys.exit(1)

    workflow = EvaluationWorkflow()
    workflow.run_evaluation()


if __name__ == "__main__":
    main()
