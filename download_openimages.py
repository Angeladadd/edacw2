#!/usr/bin/env python

"""
download_openimages_minimal.py

A script to download a small (< ~10GB) subset of the Open Images dataset using
'openimages.download(...)' for a few classes, then generate 'images_list.txt'
containing paths to the downloaded .jpg files.

Usage:
    python download_openimages_minimal.py

After running, you'll have:
- A directory "OpenImagesSubset" containing subfolders (one per class).
- A file "images_list.txt" listing all .jpg files downloaded.
"""

import os
from openimages.download import download_dataset

# Adjust these as needed
CLASSES = ["Cat", "Dog", "Car"]   # Example classes to download
DATA_DIR = "OpenImagesSubset"     # Folder where images will be stored
LIMIT_PER_CLASS = 2000          # Max images per class (adjust to keep under 10GB total)

def main():
    os.makedirs(DATA_DIR, exist_ok=True)

    print(f"Downloading up to {LIMIT_PER_CLASS} images for each class: {CLASSES}")
    print(f"Images will be stored under: {DATA_DIR}\n")

    # Download each class separately
    for class_name in CLASSES:
        print(f"--- Downloading class: '{class_name}' ---")
        download_dataset(
            dest_dir=DATA_DIR,
            class_labels=[class_name],
            limit=LIMIT_PER_CLASS,
            # Optional parameters you could set:
            # image_size=800,  # to limit resolution
            # Then you can add more arguments as needed
        )
        print()

    # Generate images_list.txt with paths to all downloaded JPG files
    images_list_path = "images_list.txt"
    print(f"Generating '{images_list_path}' with paths to downloaded images...")
    count = 0
    with open(images_list_path, 'w') as f:
        for root, dirs, files in os.walk(DATA_DIR):
            for filename in files:
                if filename.lower().endswith('.jpg'):
                    full_path = os.path.join(root, filename)
                    f.write(full_path + "\n")
                    count += 1

    print(f"\nDone! Downloaded images are in '{DATA_DIR}'.")
    print(f"'{images_list_path}' contains {count} lines (one per image).")

if __name__ == "__main__":
    main()