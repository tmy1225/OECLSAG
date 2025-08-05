import subprocess
import os
import sys


SRC_DIR = f"/home/jwyjohn/Playground/tifs_exp/omonero"
RING_SIZE = int(sys.argv[1])


def build_project():
    """Build the project using make with gcc-11 in the specified directory"""
    env = os.environ.copy()
    # env["CC"] = "gcc-11"
    # env["CXX"] = "g++-11"

    make_command = ["make", "-j"]

    try:
        print(f"Building project in directory: {SRC_DIR}")
        result = subprocess.run(
            make_command,
            cwd=SRC_DIR,
            env=env,
            check=True,
            capture_output=True,
            text=True,
        )
        print("Build completed successfully")
        if result.stdout:
            print(f"stdout: {result.stdout}")
    except subprocess.CalledProcessError as e:
        print(f"Error during build: {e}")
        print(f"stderr: {e.stderr}")
        if e.stdout:
            print(f"stdout: {e.stdout}")
    except FileNotFoundError:
        print("Error: make command not found")


def modify_wallet_file(target_ring_size: int):
    # // MIN_RING_SIZE[fd38dfa3]
    sed_command = [
        "sed",
        "-i",
        f"s/return [0-9]\\+; \\/\\/ MIN_RING_SIZE\\[fd38dfa3\\]/return {target_ring_size}; \\/\\/ MIN_RING_SIZE[fd38dfa3]/",
        f"{SRC_DIR}/src/wallet/wallet2.cpp",
    ]

    try:
        result = subprocess.run(sed_command, check=True, capture_output=True, text=True)
        print(f"File modified successfully - ring size changed to {target_ring_size}")
    except subprocess.CalledProcessError as e:
        print(f"Error running sed command: {e}")
        print(f"stderr: {e.stderr}")
    except FileNotFoundError:
        print("Error: sed command not found or file doesn't exist")


def modify_cold_signing_file(target_ring_size: int):
    sed_command = [
        "sed",
        "-i",
        f"s/RING_SIZE = [0-9]\\+/RING_SIZE = {target_ring_size}/",
        f"{SRC_DIR}/src/experiments/cold_signing.py",
    ]

    try:
        result = subprocess.run(sed_command, check=True, capture_output=True, text=True)
        print(f"File modified successfully - ring size changed to {target_ring_size}")
    except subprocess.CalledProcessError as e:
        print(f"Error running sed command: {e}")
        print(f"stderr: {e.stderr}")
    except FileNotFoundError:
        print("Error: sed command not found or file doesn't exist")


if __name__ == "__main__":
    modify_wallet_file(RING_SIZE)
    modify_cold_signing_file(RING_SIZE)
    build_project()
