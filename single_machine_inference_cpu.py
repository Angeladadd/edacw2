#!/usr/bin/env python

import sys
import os
import cv2
import json
import torch
import torch.nn.functional as F
import torchvision.transforms as transforms
from PIL import Image

"""
Single-machine, CPU-only image classification in Python,
mapping the numeric ImageNet class ID to a human-readable label.

Usage:
    python single_machine_inference_cpu_with_labels.py <images_list.txt> <model_file> <output_folder>

1. <images_list.txt>: 
   A text file where each line is a path to an image (JPEG, PNG, etc.).

2. <model_file>:
   - If using a TorchScript model, this should be a .pt file (e.g., 'resnet50_traced.pt').
   - Alternatively, you could skip providing a file if you plan to load a standard
     torchvision model directly in the code.

3. <output_folder>:
   The directory where predictions for each image will be saved.

Make sure you have 'imagenet_class_index.json' in the same folder,
which maps indices [0..999] to human-readable labels.
"""

def load_image_paths(list_file):
    """
    Reads image paths from a text file, returns as a list of strings.
    """
    paths = []
    with open(list_file, 'r') as f:
        for line in f:
            line = line.strip()
            if line:
                paths.append(line)
    return paths

def load_imagenet_labels(json_path="imagenet_class_index.json"):
    """
    Loads a JSON mapping of ImageNet indices to labels.
    Returns a dict: {int_index: "label_name"}
    Example of JSON structure:
    {
      "0": ["n01440764", "tench"],
      "1": ["n01443537", "goldfish"],
      ...
      "283": ["n02123394", "Persian_cat"],
      ...
    }
    """
    with open(json_path, 'r') as f:
        class_idx = json.load(f)
    idx_to_label = {}
    for k, v in class_idx.items():
        idx = int(k)
        label_name = v[1]  # e.g. "Persian_cat"
        idx_to_label[idx] = label_name
    return idx_to_label

def main():
    if len(sys.argv) < 4:
        print("Usage: python single_machine_inference_cpu_with_labels.py <images_list.txt> <model_file> <output_folder>")
        sys.exit(1)

    images_list = sys.argv[1]
    model_file = sys.argv[2]
    output_folder = sys.argv[3]

    # Create the output folder if it doesn't exist
    if not os.path.exists(output_folder):
        os.makedirs(output_folder, exist_ok=True)

    # --- Step 1: Load image paths from the list ---
    all_paths = load_image_paths(images_list)

    # --- Step 2: Load the pre-trained model ---
    # Option A: TorchScript model (e.g. "resnet50_traced.pt")
    model = torch.jit.load(model_file)
    model.eval()

    # Option B (comment out above lines if you want this):
    # from torchvision import models
    # model = models.resnet50(pretrained=True)
    # model.eval()

    # Force CPU
    device = torch.device("cpu")
    model.to(device)

    # --- Step 3: Define transforms for image preprocessing ---
    transform = transforms.Compose([
        transforms.Resize((224, 224)),                # Resize image
        transforms.ToTensor(),                        # Convert to PyTorch tensor
        transforms.Normalize(                         # ImageNet mean & std
            mean=[0.485, 0.456, 0.406],
            std=[0.229, 0.224, 0.225]
        )
    ])

    # --- Step 4: Load ImageNet label map ---
    idx_to_label = load_imagenet_labels("imagenet_class_index.json")

    # --- Step 5: Classify each image and map to readable label ---
    output_file = os.path.join(output_folder, "predictions.txt")
    with open(output_file, 'w') as fout:
        for img_path in all_paths:
            # Read image with OpenCV (BGR format)
            img_bgr = cv2.imread(img_path, cv2.IMREAD_COLOR)
            if img_bgr is None:
                print(f"Warning: Could not read image {img_path}")
                continue

            # Convert BGR to RGB
            img_rgb = cv2.cvtColor(img_bgr, cv2.COLOR_BGR2RGB)

            # Convert numpy array to PIL Image
            pil_img = Image.fromarray(img_rgb)

            # Apply transforms
            input_tensor = transform(pil_img)         # shape: [3, 224, 224]
            input_tensor = input_tensor.unsqueeze(0)  # shape: [1, 3, 224, 224]

            # Move tensor to CPU device
            input_tensor = input_tensor.to(device)

            # Inference
            with torch.no_grad():
                outputs = model(input_tensor)         # shape: [1, 1000]
                probs = F.softmax(outputs, dim=1)     # optional: convert to probabilities
                pred_idx = torch.argmax(probs, dim=1).item()

            # Map numeric index -> human-readable label
            label_name = idx_to_label.get(pred_idx, "Unknown")

            # Write the prediction to file in the format:
            # <image_path>,<numeric_class_id>,<human_label>
            fout.write(f"{img_path},{pred_idx},{label_name}\n")

    print(f"Done! Predictions saved to {output_file}.")

if __name__ == "__main__":
    main()