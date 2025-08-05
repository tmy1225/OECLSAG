#!/usr/bin/env python3
"""
Monero test network runner - starts N monerod nodes and wallets for testing
"""
import sys
import time
import subprocess
import signal
import socket
import os
from pathlib import Path


class MoneroTestNetwork:
    def __init__(self, n_nodes=4, n_wallets=6, branch="dev-expall"):
        self.n_nodes = n_nodes
        self.n_wallets = n_wallets
        self.branch = branch
        self.processes = []
        self.outputs = []

        # Configuration
        self.python = "/home/jwyjohn/miniconda3/envs/clsagobf/bin/python"
        self.builddir = (
            f"/home/jwyjohn/Playground/tifs_exp/omonero/build/Linux/{branch}/release"
        )
        self.wallet_dir = f"{self.builddir}/functional-tests-directory"
        self.tests_dir = f"{self.builddir}/tests/functional_tests"
        self.difficulty = 1

        # Port ranges
        self.rpc_port_base = 18180
        self.p2p_port_base = 18280
        self.zmq_port_base = 18380
        self.zmq_pub_port_base = 18480
        self.wallet_port_base = 18090

        # Create directories
        Path(self.wallet_dir).mkdir(parents=True, exist_ok=True)
        Path(self.tests_dir).mkdir(parents=True, exist_ok=True)

    def get_monerod_command(self, node_id: int):
        """Generate command line for monerod node"""
        rpc_port = self.rpc_port_base + node_id
        p2p_port = self.p2p_port_base + node_id
        zmq_port = self.zmq_port_base + node_id
        zmq_pub_port = self.zmq_pub_port_base + node_id
        data_dir = f"{self.wallet_dir}/monerod{node_id}"

        cmd = [
            f"{self.builddir}/bin/monerod",
            "--regtest",
            "--fixed-difficulty",
            str(self.difficulty),
            "--no-igd",
            "--p2p-bind-port",
            str(p2p_port),
            "--rpc-bind-port",
            str(rpc_port),
            "--zmq-rpc-bind-port",
            str(zmq_port),
            "--zmq-pub",
            f"tcp://127.0.0.1:{zmq_pub_port}",
            "--non-interactive",
            "--disable-dns-checkpoints",
            "--check-updates",
            "disabled",
            "--rpc-ssl",
            "disabled",
            "--data-dir",
            data_dir,
            "--log-level",
            "1",
        ]

        # Node-specific configurations
        if node_id == 0:
            cmd.append("--offline")  # Main offline node
        elif node_id == 1:
            # RPC payment node
            cmd.extend(
                [
                    "--rpc-payment-address",
                    "44SKxxLQw929wRF6BA9paQ1EWFshNnKhXM3qz6Mo3JGDE2YG3xyzVutMStEicxbQGRfrYvAAYxH6Fe8rnD56EaNwUiqhcwR",
                    "--rpc-payment-difficulty",
                    str(self.difficulty),
                    "--rpc-payment-credits",
                    "5000",
                    "--offline",
                ]
            )
        elif node_id >= 2:
            # Online nodes connected to each other
            if node_id == 2:
                cmd.extend(
                    ["--add-exclusive-node", f"127.0.0.1:{self.p2p_port_base + 3}"]
                )
            elif node_id == 3:
                cmd.extend(
                    ["--add-exclusive-node", f"127.0.0.1:{self.p2p_port_base + 2}"]
                )

        return cmd

    def get_esign_server_command(self):
        """Generate command line for zmqserver"""
        return [
            f"{self.builddir}/bin/monero-esign-srv",
        ]

    def get_esigndec_server_command(self):
        """Generate command line for zmqserver"""
        return [
            f"{self.builddir}/bin/monero-esigndec-srv",
        ]

    def get_wallet_command(self, wallet_id):
        """Generate command line for wallet"""
        wallet_port = self.wallet_port_base + wallet_id

        cmd = [
            f"{self.builddir}/bin/monero-wallet-rpc",
            "--wallet-dir",
            self.wallet_dir,
            "--rpc-bind-port",
            str(wallet_port),
            "--disable-rpc-login",
            "--rpc-ssl",
            "disabled",
            "--daemon-ssl",
            "disabled",
            "--log-level",
            "1",
            "--allow-mismatched-daemon-version",
        ]

        # Wallet-specific configurations
        if wallet_id < 4:
            # Connect to main offline monerod
            cmd.extend(["--daemon-port", str(self.rpc_port_base)])
            if wallet_id == 0:
                cmd.extend(["--log-file", f"{self.wallet_dir}/wallet0.log"])
        elif wallet_id == 4:
            # Connect to first online monerod
            cmd.extend(["--daemon-port", str(self.rpc_port_base + 2)])
        else:
            # Offline wallet
            cmd.append("--offline")

        return cmd

    def set_cpu_affinity(self, pid: int, cpu_id: int):
        """Set CPU affinity for a process using taskset"""
        try:
            subprocess.run(
                ["taskset", "-cp", str(cpu_id), str(pid)],
                check=True,
                capture_output=True,
                text=True,
            )
            print(f"Set CPU affinity for PID {pid} to CPU {cpu_id}")
        except subprocess.CalledProcessError as e:
            print(f"Failed to set CPU affinity for PID {pid}: {e}")

    def start_processes(self):
        """Start all monerod, wallet, and zmqserver processes"""
        print(
            f"Starting {self.n_nodes} monerod nodes, {self.n_wallets} wallets, and zmqserver..."
        )

        # Start esign server first (CPU 0)
        cmd = self.get_esign_server_command()
        print(f"Starting zmqserver: {' '.join(cmd)}")

        log_file = open(f"{self.tests_dir}/esign_server.log", "a+")
        process = subprocess.Popen(cmd, stdout=log_file, stderr=log_file)

        self.processes.append(process)
        self.outputs.append(log_file)

        # Set CPU affinity for zmqserver
        self.set_cpu_affinity(process.pid, 0)

        # Start esigndec server (CPU 1)
        cmd = self.get_esigndec_server_command()
        print(f"Starting zmqserver: {' '.join(cmd)}")

        log_file = open(f"{self.tests_dir}/esigndec_server.log", "a+")
        process = subprocess.Popen(cmd, stdout=log_file, stderr=log_file)

        self.processes.append(process)
        self.outputs.append(log_file)

        # Set CPU affinity for zmqserver
        self.set_cpu_affinity(process.pid, 1)

        # Start monerod nodes (CPUs 2, 3, 4, ...)
        for i in range(self.n_nodes):
            cmd = self.get_monerod_command(i)
            cpu_id = 2 + i
            print(f"Starting monerod {i}: {' '.join(cmd)}")

            log_file = open(f"{self.tests_dir}/monerod{i}.log", "a+")
            process = subprocess.Popen(cmd, stdout=log_file, stderr=log_file)

            self.processes.append(process)
            self.outputs.append(log_file)

            # Set CPU affinity for monerod
            self.set_cpu_affinity(process.pid, cpu_id)

        # Start wallet processes (CPUs 8, 9, 10, 11, ...)
        for i in range(self.n_wallets):
            cmd = self.get_wallet_command(i)
            cpu_id = 8 + i
            print(f"Starting wallet {i}: {' '.join(cmd)}")

            log_file = open(f"{self.tests_dir}/wallet{i}.log", "a+")
            process = subprocess.Popen(cmd, stdout=log_file, stderr=log_file)

            self.processes.append(process)
            self.outputs.append(log_file)

            # Set CPU affinity for wallet
            self.set_cpu_affinity(process.pid, cpu_id)

    def wait_for_startup(self, timeout=10):
        """Wait for all services to start up"""
        ports = [5555]  # Add zmqserver port
        ports.extend([self.rpc_port_base + i for i in range(self.n_nodes)])
        ports.extend([self.wallet_port_base + i for i in range(self.n_wallets)])

        print("Waiting for services to start...")
        for attempt in range(timeout):
            time.sleep(1)
            all_ready = True

            for port in ports:
                sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                sock.settimeout(2)
                if sock.connect_ex(("127.0.0.1", port)) != 0:
                    all_ready = False
                    sock.close()
                    break
                sock.close()

            if all_ready:
                print("All services started successfully!")
                return True

        print("Failed to start all services within timeout")
        return False

    def stop_all(self):
        """Stop all processes"""
        print("Stopping all processes...")
        for process in self.processes:
            try:
                process.terminate()
            except:
                pass

        # Wait for graceful shutdown
        for process in self.processes:
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()

        # Close log files
        for output in self.outputs:
            output.close()

    def run(self):
        """Main run loop"""

        def signal_handler(signum, frame):
            print("\nCtrl+C received")
            self.stop_all()
            sys.exit(0)

        signal.signal(signal.SIGINT, signal_handler)

        try:
            self.start_processes()

            if not self.wait_for_startup():
                self.stop_all()
                sys.exit(1)

            print("Test network is running. Use Ctrl+C to stop.")
            while True:
                time.sleep(1)

        except Exception as e:
            print(f"Error: {e}")
            self.stop_all()
            sys.exit(1)


def main():
    """Main entry point"""
    if len(sys.argv) > 1:
        try:
            n_nodes = int(sys.argv[1])
            n_wallets = int(sys.argv[2]) if len(sys.argv) > 2 else 6
        except (ValueError, IndexError):
            print("Usage: python monero_test_runner.py [n_nodes] [n_wallets]")
            sys.exit(1)
    else:
        n_nodes = 4
        n_wallets = 6

    network = MoneroTestNetwork(n_nodes=n_nodes, n_wallets=n_wallets)
    network.run()


if __name__ == "__main__":
    main()
