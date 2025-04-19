data "harvester_image" "img" {
  display_name = var.img_display_name
  namespace    = "harvester-public"
}

data "harvester_ssh_key" "mysshkey" {
  name      = var.keyname
  namespace = var.namespace
}

data "harvester_ssh_key" "devkey" {
  name      = var.devkeyname
  namespace = var.namespace
}

locals {
  lecturer_key = file(var.lecturerkeypath)
}

resource "random_id" "secret" {
  byte_length = 5
}

resource "harvester_cloudinit_secret" "cloud-config" {
  name      = "cloud-config-${random_id.secret.hex}"
  namespace = var.namespace

  user_data = templatefile("cloud-init.tmpl.yml", {
      public_key_openssh = data.harvester_ssh_key.mysshkey.public_key
      dev_key_openssh = data.harvester_ssh_key.devkey.public_key
      lecturer_key_openssh = local.lecturer_key
    })
}

resource "harvester_virtualmachine" "hostvm" {
  
  count = 1

  name                 = "${var.username}-host-${format("%02d", count.index + 1)}-${random_id.secret.hex}"
  namespace            = var.namespace
  restart_after_update = true

  description = "Cluster Host Node"

  cpu    = 2
  memory = "4Gi"

  efi         = true
  secure_boot = false

  run_strategy    = "RerunOnFailure"
  hostname        = "${var.username}-host-${format("%02d", count.index + 1)}-${random_id.secret.hex}"
  reserved_memory = "100Mi"
  machine_type    = "q35"

  network_interface {
    name           = "nic-1"
    wait_for_lease = true
    type           = "bridge"
    network_name   = var.network_name
  }

  disk {
    name       = "rootdisk"
    type       = "disk"
    size       = "10Gi"
    bus        = "virtio"
    boot_order = 1

    image       = data.harvester_image.img.id
    auto_delete = true
  }

  tags = {
    condenser_ingress_isEnabled = true
    condenser_ingress_isAllowed = true
    condenser_ingress_prometheus_hostname = "${var.username}-prometheus"
    condenser_ingress_prometheus_port = 9090
    condenser_ingress_node_hostname = "${var.username}-node"
    condenser_ingress_node_port = 9100
    condenser_ingress_grafana_hostname = "${var.username}-grafana"
    condenser_ingress_grafana_port = 3000
    condenser_ingress_webserver_hostname = "${var.username}-web"
    condenser_ingress_webserver_port = 8001
  }

  cloudinit {
    user_data_secret_name = harvester_cloudinit_secret.cloud-config.name
  }
}

resource "harvester_virtualmachine" "workervm" {
  
  count = var.worker_count

  name                 = "${var.username}-worker-${format("%02d", count.index + 1)}-${random_id.secret.hex}"
  namespace            = var.namespace
  restart_after_update = true

  description = "Cluster Compute Node"

  cpu    = 4
  memory = "32Gi"

  efi         = true
  secure_boot = false

  run_strategy    = "RerunOnFailure"
  hostname        = "${var.username}-worker-${format("%02d", count.index + 1)}-${random_id.secret.hex}"
  reserved_memory = "100Mi"
  machine_type    = "q35"

  network_interface {
    name           = "nic-1"
    wait_for_lease = true
    type           = "bridge"
    network_name   = var.network_name
  }

  disk {
    name       = "rootdisk"
    type       = "disk"
    size       = "50Gi"
    bus        = "virtio"
    boot_order = 1

    image       = data.harvester_image.img.id
    auto_delete = true
  }

  disk {
    name       = "datadisk"
    type       = "disk"
    size       = "200Gi"
    bus        = "virtio"
    boot_order = 2

    auto_delete = true
  }

  tags = merge(
    {
      condenser_ingress_isEnabled = true
      condenser_ingress_isAllowed = true
    },
    # only when count.index == 0 add this extra map; otherwise merge in an empty map
    count.index == 0
      ? { 
        condenser_ingress_neo_hostname = "${var.username}-neo"
        condenser_ingress_neo_port = 7474
      }
      : {}
  )

  cloudinit {
    user_data_secret_name = harvester_cloudinit_secret.cloud-config.name
  }
}