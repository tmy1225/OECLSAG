from __future__ import print_function
import sys
import time
import subprocess
import signal
from signal import SIGTERM
import socket
import string
import os


def signal_handler(signal, frame):
    print("\nCtrl+C received")
    print("Stopping servers...")
    kill()

    if True:
        for p in processes:
            p.wait()
    else:
        for i in range(10):
            n_returncode = 0
            for p in processes:
                p.poll()
                if p.returncode:
                    n_returncode += 1
            if n_returncode == len(processes):
                print(
                    "All done: " + string.join([x.returncode for x in processes], ", ")
                )
                break
            time.sleep(1)
        for p in processes:
            if not p.returncode:
                print("Failed to stop process")

    sys.exit(0)


branch = "dev-expall"
python = "/home/jwyjohn/miniconda3/envs/clsagobf/bin/python"
builddir = f"/home/jwyjohn/Playground/tifs_exp/omonero/build/Linux/{branch}/release"


# a main offline monerod, does most of the tests
# a restricted RPC monerod setup with RPC payment
# two local online monerods connected to each other
N_MONERODS = 4

# 4 wallets connected to the main offline monerod
# 1 wallet connected to the first local online monerod
# 1 offline wallet
N_WALLETS = 6

WALLET_DIRECTORY = builddir + "/functional-tests-directory"
FUNCTIONAL_TESTS_DIRECTORY = builddir + "/tests/functional_tests"
DIFFICULTY = 1

monerod_base = [
    builddir + "/bin/monerod",
    "--regtest",
    "--fixed-difficulty",
    str(DIFFICULTY),
    "--no-igd",
    "--p2p-bind-port",
    "monerod_p2p_port",
    "--rpc-bind-port",
    "monerod_rpc_port",
    "--zmq-rpc-bind-port",
    "monerod_zmq_port",
    "--zmq-pub",
    "monerod_zmq_pub",
    "--non-interactive",
    "--disable-dns-checkpoints",
    "--check-updates",
    "disabled",
    "--rpc-ssl",
    "disabled",
    "--data-dir",
    "monerod_data_dir",
    "--log-level",
    "1",
]
monerod_extra = [
    ["--offline"],
    [
        "--rpc-payment-address",
        "44SKxxLQw929wRF6BA9paQ1EWFshNnKhXM3qz6Mo3JGDE2YG3xyzVutMStEicxbQGRfrYvAAYxH6Fe8rnD56EaNwUiqhcwR",
        "--rpc-payment-difficulty",
        str(DIFFICULTY),
        "--rpc-payment-credits",
        "5000",
        "--offline",
    ],
    ["--add-exclusive-node", "127.0.0.1:18283"],
    ["--add-exclusive-node", "127.0.0.1:18282"],
]
wallet_base = [
    builddir + "/bin/monero-wallet-rpc",
    "--wallet-dir",
    WALLET_DIRECTORY,
    "--rpc-bind-port",
    "wallet_port",
    "--disable-rpc-login",
    "--rpc-ssl",
    "disabled",
    "--daemon-ssl",
    "disabled",
    "--log-level",
    "1",
    "--allow-mismatched-daemon-version",
]
wallet_extra = [
    ["--daemon-port", "18180", "--log-file", WALLET_DIRECTORY + "/wallet0.log"],
    ["--daemon-port", "18180"],
    ["--daemon-port", "18180"],
    ["--daemon-port", "18180"],
    ["--daemon-port", "18182"],
    ["--offline"],
]

command_lines = []
processes = []
outputs = []
ports = []

for i in range(N_MONERODS):
    command_lines.append(
        [
            (
                str(18180 + i)
                if x == "monerod_rpc_port"
                else (
                    str(18280 + i)
                    if x == "monerod_p2p_port"
                    else (
                        str(18380 + i)
                        if x == "monerod_zmq_port"
                        else (
                            "tcp://127.0.0.1:" + str(18480 + i)
                            if x == "monerod_zmq_pub"
                            else (
                                builddir
                                + "/functional-tests-directory/monerod"
                                + str(i)
                                if x == "monerod_data_dir"
                                else x
                            )
                        )
                    )
                )
            )
            for x in monerod_base
        ]
    )
    if i < len(monerod_extra):
        command_lines[-1] += monerod_extra[i]
    outputs.append(
        open(FUNCTIONAL_TESTS_DIRECTORY + "/monerod" + str(i) + ".log", "a+")
    )
    ports.append(18180 + i)

for i in range(N_WALLETS):
    command_lines.append(
        [str(18090 + i) if x == "wallet_port" else x for x in wallet_base]
    )
    if i < len(wallet_extra):
        command_lines[-1] += wallet_extra[i]
    outputs.append(open(FUNCTIONAL_TESTS_DIRECTORY + "/wallet" + str(i) + ".log", "a+"))
    ports.append(18090 + i)

print("Starting servers...")
try:
    # for i in range(1, len(command_lines)):
    for i in range(len(command_lines)):
        # print("Running: " + str(command_lines[i]))
        print("Running: " + " ".join(command_lines[i]))
        processes.append(subprocess.Popen(command_lines[i], stdout=outputs[i]))
except Exception as e:
    print("Error: " + str(e))
    sys.exit(1)


def kill():
    for i in range(len(processes)):
        try:
            processes[i].send_signal(SIGTERM)
        except:
            pass


# wait for error/startup
for i in range(10):
    time.sleep(1)
    all_open = True
    # for port in ports[1:]:
    for port in ports:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(1)
        if s.connect_ex(("127.0.0.1", port)) != 0:
            all_open = False
            break
        s.close()
    if all_open:
        break

if not all_open:
    print("Failed to start wallet or daemon")
    kill()
    sys.exit(1)

print("Use Crtl+C to stop the servers.")
signal.signal(signal.SIGINT, signal_handler)
while True:
    time.sleep(1)
