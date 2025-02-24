python single_machine_inference_cpu.py images_list.txt resnet152_traced.pt outputs
python extract_feature.py images_list.txt outputs
python similarity_search.py images_list.txt outputs/image_features.pkl 5