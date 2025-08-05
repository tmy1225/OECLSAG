#!/usr/bin/env python3

import os
import json
import glob
from scapy.all import PcapReader


def analyze_pcap(pcap_file):
    """Analyze a single pcap file and return packet count and total bytes"""
    try:
        total_bytes = 0
        packet_count = 0

        with PcapReader(pcap_file) as pcap_reader:
            for packet in pcap_reader:
                total_bytes += len(packet)
                packet_count += 1

        return {
            "packets": packet_count,
            "bytes": total_bytes,
            "bytes_per_tx": total_bytes // 10,
            "bytes_per_sig": total_bytes // 40,
        }
    except Exception:
        return {"packets": 0, "bytes": 0}


def main():
    # Find all pcap files in current directory
    pcap_files = glob.glob("*.pcap") + glob.glob("*.pcapng") + glob.glob("*.cap")

    results = {}

    for pcap_file in pcap_files:
        results[pcap_file] = analyze_pcap(pcap_file)

    # Output JSON only
    print(json.dumps(results, indent=2))


if __name__ == "__main__":
    main()
