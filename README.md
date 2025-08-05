# Obfuscation for CLSAG in Monero

Copyright (c) 2014-2022 The Monero Project.
Portions Copyright (c) 2012-2013 The Cryptonote developers.

## Experiment setups

1.  Re-implementation of our scheme based on v0.18.4.1
2.  Separation of esign and esigndec executables, see the compiled `monero-esign-srv` and `monero-esigndec-srv`
3.  Updated single-threaded TPS and transfer latency data under different scenarios, see `src/experiments/evaluation_results`
4.  Updated communication data between esign and esigndec under different ring sizes, see `src/experiments/evaluation_results`
5.  Changes can be viewed via `git diff --stat v``0.18.4.1`, etc.
```
 CMakeLists.txt                     |  11 ++++++++
 Makefile                           |   2 +-
 README.md                          | 106 +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
 src/crypto/CMakeLists.txt          |   4 ++-
 src/cryptonote_core/blockchain.cpp |  21 +++++++--------
 src/ringct/CMakeLists.txt          | 112 +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
 src/ringct/rctSigs.cpp             | 172 ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
 src/ringct/rctTypes.h              |  72 +++++++++++++++++++++++++++++++++++++++++++++++++++
 src/rpc/core_rpc_server.cpp        |   2 +-
 src/wallet/wallet2.cpp             |   4 +--
 10 files changed, 491 insertions(+), 15 deletions(-)
```

## How to build

Ensure you have basic development tools. First, refer to the [https://github.com/monero-project/monero](https://github.com/monero-project/monero) documentation to install necessary tools and libraries, then additionally install gmp, ntl, and zmq; for macOS example:

```
brew install cmake gmp ntl zmq
```

Locate the installation paths of each library:

```
brew link gmp
brew link ntl
brew link zmq
```

Replace the corresponding library paths in `CMakeLists.txt`:

```
find_library(NTL_LIB ntl PATHS /opt/homebrew/Cellar/ntl/11.5.1 /usr/lib /usr/lib/x86_64-linux-gnu)
if(NOT NTL_LIB)
  message(FATAL_ERROR "ntl library not found.  Rerun cmake with -DCMAKE_PREFIX_PATH="<path to lib1>;<path to lib2>"")
endif()

find_library(GMP_LIB gmp PATHS /opt/homebrew/Cellar/gmp/6.3.0 /usr/lib /usr/lib/x86_64-linux-gnu)
if(NOT GMP_LIB)
  message(FATAL_ERROR "gmp library not found.  Rerun cmake with -DCMAKE_PREFIX_PATH="<path to lib1>;<path to lib2>"")
endif()
```

Refer to the original `CMakeLists.txt` file for the specific path format.

After preparation, follow the official Monero documentation to run `make`. In addition to the original Monero node binaries, `monero-esign-srv` and `monero-esigndec-srv` are the two server-side binaries for remote signing.

## Customize configuration

The server address and port number are mainly modified in the source code for `"tcp://``localhost:5556``"` and `"tcp://``localhost:5555``"`. You can directly search for these two code snippets in VSCode to locate the specific positions.

## Monero Node Transfer Test

First, install Python 3.9+ and corresponding dependencies:
```
pip install requests psutil monotonic zmq deepdiff srsly
```
Go to the `src/zmq_server/experiments` directory and modify the following lines in `set_up_env.py` according to the actual situation:
```
branch = "release-v0.18"
python = "/Users/jwyjohn/miniconda3/envs/clsagobf/bin/python"
# The architecture under macOS is Darwin, and so on for other systems
builddir = f"/Users/jwyjohn/Desktop/Projects/monero/build/Darwin/{branch}/release"
```
Open a new terminal and run:
```
python3 set_up_env.py
```

Start the test environment. The test environment is successfully started when `Use Crtl+C to stop the servers.` appears. 
Open another terminal and run the two signing servers:

```
./build/Linux/dev-expall/release/bin/monero-esign-srv
```
and
```
./build/Linux/dev-expall/release/bin/monero-esigndec-srv
```

Then use:

```
python3 cold_signing.py
```

Run the test. You should see output similar to the following in the `cold_signing.py` terminal:

```
$ python3 cold_signing.py
Running cold signing benchmark (ring size 16)...
Command: /home/jwyjohn/miniconda3/envs/clsagobf/bin/python cold_signing.py
Output: Resetting blockchain
Creating hot and cold wallet
Mining some blocks
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70339161555586, 'amount_out': 70336562355586, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70336462355586, 'dummy_outputs': 0, 'extra': '01d7d271452d7114f6bfbaebc16477b9e5da875d4f329da711fcb4d2bff8689fa60209010000000000000000', 'fee': 2599200000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70339027394282, 'amount_out': 70336428194282, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70336328194282, 'dummy_outputs': 0, 'extra': '012ae5f6fd1b28a3a4fed1a67bf80fd96556a9952c22d9513d6ad2a5c23a867ee10209010000000000000000', 'fee': 2599200000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338893233234, 'amount_out': 70336292833234, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70336192833234, 'dummy_outputs': 0, 'extra': '01aa561a602a68fba52a962d61b62b10b56b38bfe81c5cdc320d93d43d6ca5300b0209010000000000000000', 'fee': 2600400000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338759072442, 'amount_out': 70336159872442, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70336059872442, 'dummy_outputs': 0, 'extra': '01b4537a25d380f1dc1acd2ddc901d4245f2c47e83fb122fb7ff2878ec6ac623380209010000000000000000', 'fee': 2599200000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338624911906, 'amount_out': 70336025711906, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70335925711906, 'dummy_outputs': 0, 'extra': '0154f1f7b8e7479a6d0886f9512164cc6df45f1b6cd804995f7195e420d829032b0209010000000000000000', 'fee': 2599200000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338490751626, 'amount_out': 70335891551626, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70335791551626, 'dummy_outputs': 0, 'extra': '014d6b4851be21393799261fb7487511768c5b11b93cc3d6ff541c4a652d468e7c0209010000000000000000', 'fee': 2599200000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338356591602, 'amount_out': 70335756191602, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70335656191602, 'dummy_outputs': 0, 'extra': '019fe3d74f2aec0f18ba93c31bc3e3e6c3951693c758bf93f24894bb2c78f0030c0209010000000000000000', 'fee': 2600400000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338222431833, 'amount_out': 70335620831833, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70335520831833, 'dummy_outputs': 0, 'extra': '01ad0d2bacbf09b50c0a6a915c2939afb2107a8f74b0149c69add3858a8079da4d0209010000000000000000', 'fee': 2601600000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70338088272321, 'amount_out': 70335489072321, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70335389072321, 'dummy_outputs': 0, 'extra': '019c658af89b56615dad9e9035d22adbfb9ba50168a7a05282c5189a596bac0ef40209010000000000000000', 'fee': 2599200000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
Creating transaction in hot wallet
Signing transaction with cold wallet
{'amount_in': 70337954113064, 'amount_out': 70335353713064, 'change_address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'change_amount': 70335253713064, 'dummy_outputs': 0, 'extra': '011bf2e006a479518936a12102bfac2378261a930ee0931940768b662bdaa259ce0209010000000000000000', 'fee': 2600400000, 'payment_id': '', 'recipients': [{'address': '42ey1afDFnn4886T7196doS9GPMzexD9gXpsZJDwVjeRVdFCSoHnv7KPbBeGpzJBzHRCAs9UxqeoyFQMYbqSWYTfJJQAWDm', 'amount': 100000000}], 'ring_size': 16, 'unlock_time': 0}
Submitting transaction with hot wallet
{0: {'count': 10.0, 'mean': 59847117.8, 'std': 6590847.813059355, 'min': 56783034.0, '25%': 57417356.75, '50%': 57957705.5, '75%': 58233634.5, 'max': 78546995.0}}
{0: {'count': 10.0, 'mean': 1486073318.1, 'std': 223999762.70785454, 'min': 1382667143.0, '25%': 1397783928.75, '50%': 1418421264.5, '75%': 1440579622.0, 'max': 2120320156.0}}
```

Packet capture command:
```
tcpdump -s 0 -i eth0 port 5556 -w bench.pcap
```
