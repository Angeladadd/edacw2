#!/usr/bin/env python

import sys
import os
import pickle
import torch
import torch.nn as nn
import torch.nn.functional as F
import torchvision.transforms as transforms
import torchvision.models as models
import cv2
from PIL import Image

"""
Script B: Extract 2048-dim embedding vectors from ResNet152 (penultimate layer).

Usage:
    python extract_features.py <images_list.txt> <output_folder>

Outputs:
    <output_folder>/image_features.pkl
        - A pickle file with a list of (img_path, Tensor[2048]) tuples.
"""

def load_image_paths(list_file):
    paths = []
    with open(list_file, 'r') as f:
        for line in f:
            line = line.strip()
            if line:
                paths.append(line)
    return paths

def main():
    if len(sys.argv) < 3:
        print("Usage: python extract_features.py <images_list.txt> <output_folder>")
        sys.exit(1)

    images_list = sys.argv[1]
    output_folder = sys.argv[2]

    if not os.path.exists(output_folder):
        os.makedirs(output_folder, exist_ok=True)

    all_paths = load_image_paths(images_list)

    device = torch.device("cpu")

    # Load ResNet152
    resnet = models.resnet152(pretrained=True)
    resnet.eval()

    # Remove the final fully-connected layer
    # so the output is [batch, 2048, 1, 1]
    feature_extractor = nn.Sequential(*list(resnet.children())[:-1]).to(device)

    transform = transforms.Compose([
        transforms.Resize((224, 224)),
        transforms.ToTensor(),
        transforms.Normalize(
            mean=[0.485, 0.456, 0.406],
            std=[0.229, 0.224, 0.225]
        )
    ])

    image_features = []  # list of (img_path, feature_tensor)
    for img_path in all_paths:
        img_bgr = cv2.imread(img_path, cv2.IMREAD_COLOR)
        if img_bgr is None:
            print(f"Warning: Could not read {img_path}")
            continue

        img_rgb = cv2.cvtColor(img_bgr, cv2.COLOR_BGR2RGB)
        pil_img = Image.fromarray(img_rgb)
        input_tensor = transform(pil_img).unsqueeze(0).to(device)  # [1, 3, 224, 224]

        with torch.no_grad():
            feats_4d = feature_extractor(input_tensor)  # [1, 2048, 1, 1] for ResNet152
            feats_2d = feats_4d.view(feats_4d.size(0), -1)  # [1, 2048]
            feats = feats_2d.squeeze(0)  # shape: [2048]

        feats_cpu = feats.cpu()
        image_features.append((img_path, feats_cpu))

    # Save to a pickle file
    out_path = os.path.join(output_folder, "image_features.pkl")
    with open(out_path, "wb") as f:
        pickle.dump(image_features, f)

    print(f"Done! Extracted features for {len(image_features)} images.")
    print(f"Saved feature vectors to {out_path}")

if __name__ == "__main__":
    main()