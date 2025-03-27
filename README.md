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

### Login to the host machine for creating the cluster and pipeline

1. Get the ip of host machine
    ```
    terraform output
    ```
2. SSH to the host machine
    ```
    ssh <host_vm_ip>
    ```
3. Clone the coursework Git repo and enter the cluster environment folder
    ```
    git clone git@github.com:Angeladadd/edacw2.git
    cd edacw2/environments/create-cluster
    ```
4. Setup host machine environment
    - Download cluster token from Rancher and copy the token
    - Run the following commands

    ```sh
    export KUBECONFIG_TOKEN=<the token you copied>
    export KUBECONFIG_NAMESPALCE=<your namespace>
    ansible-playbook -i local-inventory.ini ansible/setup_host.yaml
    ``` 

5. Provision cluster
    ```
    terraform init
    terraform apply
    ```
