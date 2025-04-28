import pandas as pd
import argparse
import os

def parse_arguments():
    # Command line argument parsing
    parser = argparse.ArgumentParser(description="Image similarity analysis tool")
    parser.add_argument("tsv", type=str, help="Path to the TSV file containing image paths and similarity scores")
    parser.add_argument("--baseurl", type=str, default="https://ucabc46-eda2-web.comp0235.condenser.arc.ucl.ac.uk",
                        help="Base URL for image files (default: %(default)s)")
    parser.add_argument("--result_path", type=str, default="/beegfs/almalinux/results/similarity_result.tsv",
                      help="Directory to save result files (default: %(default)s)")
    parser.add_argument("--thresholds", nargs='+', type=float, default=[0.3, 0.5, 0.7, 0.9],
                      help="List of thresholds for analysis (default: %(default)s)")
    parser.add_argument("--top_n", type=int, default=10,
                      help="Number of top hotspot images to display (default: %(default)s)")
    return parser.parse_args()

def format_image_path(baseurl, prefix, path):
    """Format URL as {query_url}/filebasename"""
    # Extract domain and filename
    filename = os.path.basename(path)
    if prefix == '':
        return f"{baseurl}/images/{filename}"
    return f"{baseurl}/images/{filename}?prefix={prefix}"

def process_data(df, baseurl, prefix):
    """Process data and generate new paths"""
    # Convert path format
    df['image_path1'] = df['image_path1'].apply(lambda p: format_image_path(baseurl, prefix, p))
    df['image_path2'] = df['image_path2'].apply(lambda p: format_image_path(baseurl, prefix, p))
    
    # Extract common prefix (using the domain of the first path)
    first_path = df['image_path1'].iloc[0]
    prefix = first_path.split('/')[0]
    
    return df

def save_results(df, result_path):
    """Save processed results"""
    df.to_csv(result_path, sep='\t', index=False, header=False)
    print(f"\nProcessed data has been saved to: {result_path}")

def analyze_data(df, thresholds, top_n):
    """Perform statistical analysis"""
    print("\n=== Statistical Analysis Results ===")
    
    # Basic statistics
    total_pairs = len(df)
    mean_sim = df['similarity'].mean()
    print(f"Total data count: {total_pairs}")
    print(f"Average similarity: {mean_sim:.3f}")
    
    # Threshold analysis
    print("\nThreshold analysis:")
    for threshold in thresholds:
        filtered = df[df['similarity'] >= threshold]
        count = len(filtered)
        ratio = count / total_pairs
        
        # Hotspot image statistics
        all_images = pd.concat([filtered['image_path1'], filtered['image_path2']])
        hot_images = all_images.value_counts().head(top_n)
        
        print(f"\nThreshold {threshold}:")
        print(f"  Matches: {count} ({ratio:.2%})")
        print(f"  Top {top_n} hotspot images:")
        for img, cnt in hot_images.items():
            print(f"    {img}: {cnt} times")

    # Global hotspot statistics
    global_images = pd.concat([df['image_path1'], df['image_path2']])
    global_hot = global_images.value_counts().head(top_n)
    print(f"\nGlobal Top {top_n} hotspot images:")
    for img, cnt in global_hot.items():
        print(f"  {img}: {cnt} times")

def main():
    args = parse_arguments()
    
    try:
        df = pd.read_csv(args.tsv, sep='\t', names=['image_path1', 'image_path2', 'similarity'])
    except FileNotFoundError:
        print(f"Error: File {args.tsv} does not exist")
        return

    prefix = os.path.dirname(args.tsv).split('/')[-1].split('similarity')[0]
    if prefix == 'similarity':
        prefix = ''

    # Process data paths
    processed_df = process_data(df, args.baseurl, prefix)
    
    # Save results
    save_results(processed_df, args.result_path)
    
    # Perform analysis
    analyze_data(processed_df, args.thresholds, args.top_n)

    print("\n=== Analysis completed successfully! ===")
    link = f"{args.baseurl}/result?prefix={prefix}" if prefix else f"{args.baseurl}/result"
    print(f"Similarity analysis results can be downloaded at: {link}")

if __name__ == "__main__":
    main()