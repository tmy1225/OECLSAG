"""
Monero ring signature evaluation workflow
Automates testing across different ring sizes: 16, 48
Network latencies: 1ms, 10ms, 100ms, 1000ms
Node counts: 4, 8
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
        # self.ring_sizes = [16, 48]
        self.latencies = [1, 10, 100, 1000]  # milliseconds
        # self.latencies = [1, 10]  # milliseconds
        self.node_counts = [4, 8]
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
        """Clean up running processes and network rules"""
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

        # Clean up network latency rules
        self.remove_tc_rules()

        # Kill all monero processes
        self.kill_all_monero_processes()

    def setup_tc_latency(self, interface="lo", port=5556, latency_ms=100):
        """Setup traffic control latency for specific port"""
        try:
            print(f"Setting up {latency_ms}ms latency on port {port} of {interface}")

            # Remove any existing rules first
            self.remove_tc_rules(interface)

            # Add root qdisc with priority bands
            cmd1 = [
                "sudo",
                "tc",
                "qdisc",
                "add",
                "dev",
                interface,
                "root",
                "handle",
                "1:",
                "prio",
            ]
            subprocess.run(cmd1, check=True, capture_output=True, text=True)

            # Add netem qdisc with specified latency
            cmd2 = [
                "sudo",
                "tc",
                "qdisc",
                "add",
                "dev",
                interface,
                "parent",
                "1:3",
                "handle",
                "30:",
                "netem",
                "delay",
                f"{latency_ms}ms",
            ]
            subprocess.run(cmd2, check=True, capture_output=True, text=True)

            # Filter traffic to destination port
            cmd3 = [
                "sudo",
                "tc",
                "filter",
                "add",
                "dev",
                interface,
                "protocol",
                "ip",
                "parent",
                "1:0",
                "prio",
                "1",
                "u32",
                "match",
                "ip",
                "dport",
                str(port),
                "0xffff",
                "flowid",
                "1:3",
            ]
            subprocess.run(cmd3, check=True, capture_output=True, text=True)

            # Filter traffic from source port
            cmd4 = [
                "sudo",
                "tc",
                "filter",
                "add",
                "dev",
                interface,
                "protocol",
                "ip",
                "parent",
                "1:0",
                "prio",
                "1",
                "u32",
                "match",
                "ip",
                "sport",
                str(port),
                "0xffff",
                "flowid",
                "1:3",
            ]
            subprocess.run(cmd4, check=True, capture_output=True, text=True)

            print(f"Successfully applied {latency_ms}ms latency to port {port}")
            return True

        except subprocess.CalledProcessError as e:
            print(f"Failed to setup tc latency: {e}")
            if hasattr(e, "stderr") and e.stderr:
                print(f"stderr: {e.stderr}")
            return False

    def remove_tc_rules(self, interface="lo"):
        """Remove all tc rules from interface"""
        try:
            # Remove root qdisc (this removes all child qdiscs and filters)
            cmd = ["sudo", "tc", "qdisc", "del", "dev", interface, "root"]
            subprocess.run(cmd, capture_output=True, text=True)
            print(f"Removed tc rules from {interface}")
        except subprocess.CalledProcessError:
            # Ignore errors if no rules exist
            pass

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
                if (
                    "jwy-esign-remote-light/release" in line.lower()
                    and "grep" not in line
                ):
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
                    if "jwy-esign-remote-light/release" in line.lower()
                    and "grep" not in line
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

    def start_environment(self, n_nodes, latency_ms=None):
        """Start the test environment with specified number of nodes and latency"""
        print(f"\n{'='*60}")
        print(f"STARTING TEST ENVIRONMENT")
        print(
            f"Nodes: {n_nodes}, Latency: {latency_ms}ms"
            if latency_ms
            else f"Nodes: {n_nodes}, No latency"
        )
        print(f"{'='*60}")

        # Setup network latency if specified
        if latency_ms is not None:
            if not self.setup_tc_latency(latency_ms=latency_ms):
                print("Failed to setup network latency, continuing without it...")

        # Start environment with specified number of nodes
        cmd = [
            self.python,
            self.setup_env_script,
            str(n_nodes),
            "6",
        ]  # n_nodes, 6 wallets
        if latency_ms is not None:
            cmd.append(str(latency_ms))

        self.current_env_process = self.run_command(
            cmd,
            f"Starting Monero test environment ({n_nodes} nodes)",
            capture_output=False,
        )

        # Wait for environment to be ready
        print("Waiting for environment to initialize...")
        time.sleep(15)  # Give more time for larger node counts

        # Check if process is still running
        if self.current_env_process.poll() is not None:
            raise RuntimeError("Environment setup process exited unexpectedly")

        print("Environment is ready!")

    def run_benchmark(self, ring_size, n_nodes, latency_ms=None):
        """Run the cold signing benchmark"""
        config_str = f"ring{ring_size}_nodes{n_nodes}"
        if latency_ms is not None:
            config_str += f"_lat{latency_ms}ms"
        else:
            config_str += "_nolatency"

        print(f"\n{'='*60}")
        print(f"RUNNING BENCHMARK: {config_str}")
        print(f"{'='*60}")

        cmd = [self.python, self.cold_signing_script]
        result = self.run_command(
            cmd,
            f"Running cold signing benchmark ({config_str})",
            timeout=1800,  # 30 minutes timeout for benchmark
        )

        # Check if result file was created (assuming the script creates result_ring{ring_size}.json)
        result_file = f"result_ring{ring_size}.json"
        if os.path.exists(result_file):
            with open(result_file, "r") as f:
                benchmark_data = json.load(f)

            # Store results with full configuration key
            config_key = (
                f"ring{ring_size}_nodes{n_nodes}_lat{latency_ms if latency_ms else 0}ms"
            )
            self.results[config_key] = {
                "ring_size": ring_size,
                "n_nodes": n_nodes,
                "latency_ms": latency_ms,
                "benchmark_data": benchmark_data,
            }

            tps = benchmark_data.get("tps", "N/A")
            print(f"Benchmark completed. TPS: {tps}")

            # Move result file to results directory with descriptive name
            new_filename = f"result_{config_str}.json"
            new_path = self.results_dir / new_filename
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
        summary_file = self.results_dir / "evaluation_summary.json"

        summary = {
            "ring_sizes_tested": self.ring_sizes,
            "latencies_tested": self.latencies,
            "node_counts_tested": self.node_counts,
            "results": self.results,
            "timestamp": time.strftime("%Y-%m-%d %H:%M:%S"),
        }

        with open(summary_file, "w") as f:
            json.dump(summary, f, indent=2)

        print(f"\nSummary saved to {summary_file}")

        # Print summary to console
        print(f"\n{'='*80}")
        print("EVALUATION SUMMARY")
        print(f"{'='*80}")

        # Print header
        print(f"{'Configuration':<40} {'TPS':<15} {'Status'}")
        print("-" * 70)

        for ring_size in self.ring_sizes:
            for n_nodes in self.node_counts:
                for latency_ms in [None] + self.latencies:
                    config_key = f"ring{ring_size}_nodes{n_nodes}_lat{latency_ms if latency_ms else 0}ms"
                    config_display = f"Ring{ring_size}, {n_nodes}nodes, {latency_ms if latency_ms else 0}ms"

                    if config_key in self.results:
                        tps = self.results[config_key]["benchmark_data"].get(
                            "tps", "N/A"
                        )
                        if isinstance(tps, (int, float)):
                            tps_str = f"{tps:.4f}"
                        else:
                            tps_str = str(tps)
                        status = "Success"
                    else:
                        tps_str = "N/A"
                        status = "Failed"

                    print(f"{config_display:<40} {tps_str:<15} {status}")

    def run_evaluation(self):
        """Run the complete evaluation workflow"""
        # Set up signal handler
        signal.signal(signal.SIGINT, self.signal_handler)

        total_tests = (
            len(self.ring_sizes) * len(self.node_counts) * (len(self.latencies) + 1)
        )  # +1 for no latency

        print("Starting Monero Ring Signature Evaluation")
        print(f"Testing ring sizes: {self.ring_sizes}")
        print(f"Testing node counts: {self.node_counts}")
        print(f"Testing latencies: {self.latencies}ms + no latency")
        print(f"Total test configurations: {total_tests}")
        print(f"Results will be saved to: {self.results_dir}")

        start_time = time.time()
        test_count = 0

        try:
            for ring_size in self.ring_sizes:
                # Rebuild for each ring size
                try:
                    self.modify_ring_size(ring_size)
                except Exception as e:
                    print(f"\nError building ring size {ring_size}: {e}")
                    continue

                for n_nodes in self.node_counts:
                    # Test configurations: no latency + each latency level
                    test_configs = [None] + self.latencies

                    for latency_ms in test_configs:
                        test_count += 1
                        config_str = f"Ring{ring_size}, {n_nodes}nodes"
                        if latency_ms is not None:
                            config_str += f", {latency_ms}ms latency"
                        else:
                            config_str += ", no latency"

                        print(f"\n{'#'*80}")
                        print(f"TEST {test_count}/{total_tests}: {config_str}")
                        print(f"{'#'*80}")

                        try:
                            # Step 1: Start environment
                            self.start_environment(n_nodes, latency_ms)

                            # Step 2: Run benchmark
                            self.run_benchmark(ring_size, n_nodes, latency_ms)

                            # Step 3: Stop environment
                            self.stop_environment()

                            print(f"\nCompleted test: {config_str}")

                        except Exception as e:
                            print(f"\nError during test {config_str}: {e}")
                            self.stop_environment()  # Ensure cleanup

                            # Ask user if they want to continue
                            try:
                                pass
                                # response = (
                                #     input(f"\nContinue with remaining tests? (y/n): ")
                                #     .strip()
                                #     .lower()
                                # )
                                # if response != "y":
                                #     print("Evaluation stopped by user")
                                #     break
                            except KeyboardInterrupt:
                                print("\nEvaluation interrupted by user")
                                break
                    else:
                        continue  # Continue to next n_nodes
                    break  # Break from n_nodes loop if user chose not to continue
                else:
                    continue  # Continue to next ring_size
                break  # Break from ring_size loop if user chose not to continue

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
        print(f"Completed {test_count} test configurations")


def main():
    """Main entry point"""
    # Check if required files exist
    required_files = [
        "change_ring_size.py",
        "set_up_env_signencdec.py",
        "cold_signing.py",
    ]
    missing_files = [f for f in required_files if not os.path.exists(f)]

    if missing_files:
        print(f"Error: Missing required files: {missing_files}")
        sys.exit(1)

    # Check if python path exists
    python_path = "/home/jwyjohn/miniconda3/envs/clsagobf/bin/python"
    if not os.path.exists(python_path):
        print(f"Error: Python interpreter not found at {python_path}")
        sys.exit(1)

    # Check for sudo access for tc commands
    try:
        subprocess.run(
            ["sudo", "-n", "tc", "qdisc", "show"], capture_output=True, check=True
        )
        print("Sudo access for tc commands verified")
    except subprocess.CalledProcessError:
        print(
            "Warning: No sudo access for tc commands. Network latency testing may fail."
        )
        response = input("Continue anyway? (y/n): ").strip().lower()
        if response != "y":
            sys.exit(1)

    workflow = EvaluationWorkflow()
    workflow.run_evaluation()


if __name__ == "__main__":
    main()
