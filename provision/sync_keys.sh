#!/bin/bash

python generate_inventory.py

# read the SSH key path from the first argument
SSH_KEY_PATH=$1
if [ -z "$SSH_KEY_PATH" ]; then
    echo "Usage: $0 <ssh_key_path>"
    echo "Uses default SSH key prefix: /home/almalinux/.ssh/edacw2"
    SSH_KEY_PATH="/home/almalinux/.ssh/edacw2"
fi

echo "Using SSH key prefix: $SSH_KEY_PATH"

# Check if SSH keys exist
if [ ! -f "$SSH_KEY_PATH" ] || [ ! -f "$SSH_KEY_PATH.pub" ]; then
    echo "Error: SSH keys not found at $SSH_KEY_PATH or $SSH_KEY_PATH.pub"
    exit 1
fi

# Check if hosts.ini exists
if [ ! -f hosts.ini ]; then
    echo "Error: hosts.ini not found in current directory"
    exit 1
fi

# Extract loginnode IP from hosts.ini
LOGINNODE=$(grep "loginnode ansible_host=" hosts.ini | awk '{print $2}' | cut -d'=' -f2)
if [ -z "$LOGINNODE" ]; then
    echo "Error: Could not find LOGINNODE IP in hosts.ini"
    exit 1
fi

echo "Using loginnode IP: $LOGINNODE"

# Create .ssh directory on host node
ssh almalinux@$LOGINNODE "mkdir -p /home/almalinux/.ssh && chmod 700 /home/almalinux/.ssh"

# Configure SSH to accept new host keys
echo "Host *
        StrictHostKeyChecking accept-new" | ssh almalinux@$LOGINNODE "cat > /home/almalinux/.ssh/config && chmod 600 /home/almalinux/.ssh/config && chown almalinux:almalinux /home/almalinux/.ssh/config"

# Copy private key
scp "$SSH_KEY_PATH" almalinux@$LOGINNODE:/home/almalinux/.ssh/id_ed25519
ssh almalinux@$LOGINNODE "chmod 600 /home/almalinux/.ssh/id_ed25519 && chown almalinux:almalinux /home/almalinux/.ssh/id_ed25519"

# Copy public key
scp "$SSH_KEY_PATH.pub" almalinux@$LOGINNODE:/home/almalinux/.ssh/id_ed25519.pub
ssh almalinux@$LOGINNODE "chmod 644 /home/almalinux/.ssh/id_ed25519.pub && chown almalinux:almalinux /home/almalinux/.ssh/id_ed25519.pub"

# Copy hosts.ini
scp hosts.ini almalinux@$LOGINNODE:/home/almalinux/hosts.ini
ssh almalinux@$LOGINNODE "chmod 644 /home/almalinux/hosts.ini && chown almalinux:almalinux /home/almalinux/hosts.ini"

echo "Successfully synced SSH keys and hosts.ini to host node" 