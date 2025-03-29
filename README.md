# edacw2

## Environment setup

### Provision machines

1. Create a common SSH key for the whole coursework
    ```sh
    ssh-keygen -t ed25519 -f ~/.ssh/edacw2
    # Add the key to SSH agent
    eval "$(ssh-agent -s)"
    ssh-add ~/.ssh/edacw2
    ```

2. Add the public key to Rancher
3. Add the public key to GitHub
4. Edit the ```variables.tf``` to use this key
5. Provision the machines
    ```sh
    terraform init
    terraform apply
    ```
6. Sync the host ips and common key to the host machine
    ```sh
    sh sync_keys.sh
    ```

### Configure environments

1. Login to the login node
    ```sh
    ssh <loginnode ip>
    ```
2.  Clone git repo
   ```sh
   git clone git@github.com:Angeladadd/edacw2.git
   ```

5. Run ansible scripts to install dependencies and configure environments on hosts(localhost) and workers
    ```sh
    cd ~/edacw2/ansible
    # copy the inventory files
    cp ~/hosts.ini .
    # update kernel and system configuration
    ansible-playbook -i hosts.ini system.yaml
    # reboot the loginnode(this step is necessary for beegfs client config)
    sudo reboot

    # install all dependencies and config cluster
    cd ~/edacw2/ansible
    ansible-playbook -i hosts.ini install.yaml
    ```

### Image Retrival 

Dataset: https://github.com/cvdfoundation/open-images-dataset?tab=readme-ov-file#download-full-dataset-with-google-storage-transfer
