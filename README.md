# edacw2

## Environment setup(Skip these steps on the prepared cluster)

### Provision machines(On local laptop/machines outside the cluster just to create the machines)

1. Create a common SSH key for the whole coursework
    ```sh
    ssh-keygen -t ed25519 -f ~/.ssh/edacw2
    # Add the key to SSH agent
    eval "$(ssh-agent -s)"
    ssh-add ~/.ssh/edacw2
    ```

2. Add the public key to Rancher
3. Add the public key to GitHub
4. Clone git repo and Edit the ```variables.tf``` under the ```provision``` folder to use this key
   ```sh
   git clone git@github.com:Angeladadd/edacw2.git
   cd edacw2/provision
   ```
   
   ```sh
    variable keyname {
      type = string
      default = "ucabc46-edacw2" # update this key to the keyname on Rancher
    }
    variable devkeyname {
      type = string
      default = "ucabc46-edacw2" # please update this key to the same as the keyname (This was for remote connection from vscode, I forgot to delete it)
    }
   ```
6. Edit the username, network, and namespace in ```variables.tf```
7. Provision the machines
    ```sh
    terraform init
    terraform apply
    ```
8. Sync the host ips, variables and common key to the host machine. (Note: this step is necessary to generate the hosts.ini and ensure the ssh connection between the cluster nodes. If you skip this step, please manually generate the hosts.ini and ensure ssh connections can be setup from loginnode to workernodes)
    ```sh
    sh sync_keys.sh
    # if you use a customised key path(rather than /home/almalinux/.ssh/edacw2)
    # please run
    # sh sync_keys.sh <your private key path>
    # for example: sh sync_keys.sh ~/.ssh/edacw2
    ```

### Configure environments

1. Login to the login node
    ```sh
    ssh <loginnode ip>
    ```
2.  Clone git repo
   ```sh
   git clone git@github.com:Angeladadd/edacw2.git
    cd ~/edacw2/ansible
   ```
3. Optional: copy the inventory file (SKIP this step on the prepared cluster)
   ```sh
   cp ~/hosts.ini .
   ```

4. Run ansible scripts to install dependencies and update system on hosts(localhost) and workers
    ```sh
    # update kernel and system configuration
    ansible-playbook -i hosts.ini system.yaml
    # reboot the loginnode(this step is necessary for beegfs client config)
    sudo reboot
    ```

5. Install other dependencies after reboot
   ```sh
   ssh <loginnode ip>
    # install all dependencies and config cluster
    cd ~/edacw2/ansible
    ansible-playbook -i hosts.ini install.yaml
    # Configure specific env for the image retrieval pipeline
    ansible-playbook -i hosts.ini image_retrieval_env.yaml
    # Start the webserver that exposes results
    ansible-playbook -i hosts.ini webserver.yaml
    ```

## Image Retrieval Tasks

#### Capacity Test(It will take 33 hrs to run)

1. Download dataset: https://www.kaggle.com/datasets/ambityga/imagenet100 by running
   ```sh
   ansible-playbook -i hosts.ini download_dataset.yaml
   ```

2. Submit slurm jobs for image retrieval pipeline
   ```sh
   ansible-playbook -i hosts.ini run_pipeline.yaml
   ```

3. Check result

    - Simply check running status: ```squeue``` or ```sacct``` or check on grafana or [exposed webserver](https://ucabc46-web.comp0235.condenser.arc.ucl.ac.uk/slurm_job)
    - Check monitoring on [grafana dashboard]([https://ucabc46-grafana.comp0235.condenser.arc.ucl.ac.uk/d/cluster-resource-hostnode-monitoring/cluster-resource?orgId=1](https://ucabc46-grafana.comp0235.condenser.arc.ucl.ac.uk/d/cluster-resource-hostnode-monitoring/cluster-resource?orgId=1&from=now-6h&to=now)(Note: username and password are all "admin")
    - Check slurm job history on [exposed webserver](https://ucabc46-web.comp0235.condenser.arc.ucl.ac.uk/slurm_history)
    - Expose the result with quality analysis by running
      ```sh
      ansible-playbook -i hosts.ini format_result.yaml
      ```
   - Get the URL the result from the output of the format_result job and download it by opening in a browser or ```wget``` or ```curl```. Capacity test results are accessible via [https://ucabc46-web.comp0235.condenser.arc.ucl.ac.uk/result](https://ucabc46-web.comp0235.condenser.arc.ucl.ac.uk/result).
    

#### Arbitrary dataset

We use ```prefix_``` to identify different datasets: they will be downloaded in different path on BeeGFS.

1. Ensure to provide a link to a zip file that contains all the images
2. Download the customized dataset with commands:
    ```sh
    ansible-playbook -i hosts.ini download_dataset.yaml -e "prefix=test_ data_split_shards=4 image_download_url=https://storage.googleapis.com/cgsun-edacw2-benchmark/benchmark_images_500.zip"
    ```

3. Run the pipeline with customized dataset downloaded and override other configurations:
    ```sh
    ansible-playbook -i hosts.ini run_pipeline.yaml -e "prefix=test_ num_augmentations=3 top_k=20 data_split_shards=4"
    ```
4. Get and expose results
   ```sh
   ansible-playbook -i hosts.ini format_result.yaml -e "prefix=test_"
   ```
5. Check result: Same as Capacity Test

