import csv

def extract_image_urls(input_file, output_file):
    """
    Extracts the image URLs (the first column) from a TSV file and saves them to a new TSV file.
    
    Parameters:
      input_file (str): Path to the input TSV file.
      output_file (str): Path to the output TSV file that will contain only the image URLs.
    """
    with open(input_file, 'r', encoding='utf-8') as infile, \
         open(output_file, 'w', newline='', encoding='utf-8') as outfile:
        
        reader = csv.reader(infile, delimiter='\t')
        writer = csv.writer(outfile, delimiter='\t')
        
        cnt = 0
        for row in reader:
            cnt += 1
            if cnt > 50000:
                break
            # Skip any line that doesn't look like a data line (e.g., the header)
            if not row:
                continue
            # Check if the first token starts with "http" which indicates it's an image URL
            if row[0].startswith("http"):
                writer.writerow([row[0]])

if __name__ == "__main__":
    # Change these file paths as necessary for your environment.
    input_tsv = '../data/07_finally_a_real_work_load.tsv'
    output_tsv = '../data/test_image_urls.tsv'
    
    extract_image_urls(input_tsv, output_tsv)
    print(f"Extracted image URLs have been saved to {output_tsv}")