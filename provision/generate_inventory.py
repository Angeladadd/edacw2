#!/usr/bin/env python3
import json
import subprocess
import sys
import os

def get_terraform_output():
    try:
        script_dir = os.path.dirname(os.path.abspath(__file__))
        os.chdir(script_dir)
        
        result = subprocess.run(['terraform', 'output', '-json'], 
                              capture_output=True, 
                              text=True, 
                              check=True)
        return json.loads(result.stdout)
    except Exception as e:
        sys.exit(1)

def main():
    tf_output = get_terraform_output()
    
    # Get host IPs
    host_ips = tf_output.get('host_vm_ips', {}).get('value', [])
    worker_ips = tf_output.get('worker_vm_ips', {}).get('value', [])
    
    if not host_ips and not worker_ips:
        sys.exit(1)
    
    # Get username and namespace from terraform output
    username = tf_output.get('username', {}).get('value', 'ucabc46')
    namespace = tf_output.get('namespace', {}).get('value')
    
    if not namespace:
        print("Error: namespace not found in terraform output", file=sys.stderr)
        sys.exit(1)
    
    # Generate inventory content
    inventory_content = "[all:vars]\n"
    inventory_content += f"prometheus_hostname={username}-prometheus\n"
    inventory_content += f"grafana_hostname={username}-grafana\n"
    inventory_content += f"namespace={namespace}\n\n"
    
    inventory_content += "[login]\n"
    inventory_content += f"loginnode ansible_host={host_ips[0]}\n"

    inventory_content += "\n[host]\n"
    inventory_content += f"hostnode ansible_host={worker_ips[0]}\n"
    
    inventory_content += "\n[workers]\n"
    for i, ip in enumerate(worker_ips, 1):
        inventory_content += f"workernode{i} ansible_host={ip}\n"
    
    # Write to file
    with open('hosts.ini', 'w') as f:
        f.write(inventory_content)
    
    print("Generated hosts.ini successfully")

if __name__ == '__main__':
    main() 