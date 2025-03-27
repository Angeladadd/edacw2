output host_vm_ips {
  value = harvester_virtualmachine.hostvm[*].network_interface[0].ip_address
}

output host_vm_ids {
  value = harvester_virtualmachine.hostvm.*.id
}

output worker_vm_ips {
  value = harvester_virtualmachine.workervm[*].network_interface[0].ip_address
}

output worker_vm_ids {
  value = harvester_virtualmachine.workervm.*.id
}

output grafana_hostname {
  value = harvester_virtualmachine.hostvm[*].tags["condenser_ingress_grafana_hostname"]
}

output prometheus_hostname {
  value = harvester_virtualmachine.hostvm[*].tags["condenser_ingress_prometheus_hostname"]
}