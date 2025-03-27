# edacw2

## Environment setup

### Provision host machine

1. Create a common SSH key for the whole coursework
    ```sh
    ssh-keygen -t ed25519 -f ~/.ssh/edacw2
    # Add the key to SSH agent
    eval "$(ssh-agent -s)"
    ssh-add ~/.ssh/edacw2
    ```

2. Add the public key to Rancher
3. Add the public key to GitHub
4. Copy the common SSH key to host machine(This is the only ansible playbook that runs on the CNC machine)
    ```sh
    ansible-playbook -i generate_inventory.py sharecommonkey.yaml
    ```

    An alternative choice is to create a new SSH key on the host machine and copy it to Rancher and Github manually.