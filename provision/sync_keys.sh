#!/bin/bash

python generate_inventory.py

# Check if SSH keys exist
if [ ! -f ~/.ssh/edacw2 ] || [ ! -f ~/.ssh/edacw2.pub ]; then
    echo "Error: SSH keys not found at ~/.ssh/edacw2 and ~/.ssh/edacw2.pub"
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
scp ~/.ssh/edacw2 almalinux@$LOGINNODE:/home/almalinux/.ssh/id_ed25519
ssh almalinux@$LOGINNODE "chmod 600 /home/almalinux/.ssh/id_ed25519 && chown almalinux:almalinux /home/almalinux/.ssh/id_ed25519"

# Copy public key
scp ~/.ssh/edacw2.pub almalinux@$LOGINNODE:/home/almalinux/.ssh/id_ed25519.pub
ssh almalinux@$LOGINNODE "chmod 644 /home/almalinux/.ssh/id_ed25519.pub && chown almalinux:almalinux /home/almalinux/.ssh/id_ed25519.pub"

# Copy hosts.ini
scp hosts.ini almalinux@$LOGINNODE:/home/almalinux/hosts.ini
ssh almalinux@$LOGINNODE "chmod 644 /home/almalinux/hosts.ini && chown almalinux:almalinux /home/almalinux/hosts.ini"

echo "Successfully synced SSH keys and hosts.ini to host node" 