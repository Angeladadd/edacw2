#!/usr/bin/env python
# -*- coding: utf-8 -*-

import json
import subprocess
import sys

def run(command):
    return subprocess.run(command, capture_output=True, encoding='UTF-8')

def get_terraform_output(output_name):
    command = ["terraform", "output", "--json", output_name]
    result = run(command)
    return json.loads(result.stdout)

def generate_inventory():
    host_vars = {}
    for vm in ["host"]:
        ip_data = get_terraform_output(f"{vm}_vm_ips")
        for node in ip_data:
            if vm == "host":
                hostnode = node

    jd = {
        "_meta": {
            "hostvars": host_vars
        },
        "all": {
            "children": ["hostnode"],
        },
        "hostnode": { "hosts": [hostnode] },
    }
    return json.dumps(jd, indent=4)

if __name__ == "__main__":
    sys.stdout.write(str(generate_inventory()))
    sys.stdout.flush()