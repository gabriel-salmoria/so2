import os
import sys
import re

def parse_logs(log_directory):
    """
    Parses vm_*.log files in a directory to count SPTP and RawSocketEngine messages.
    """
    
    # --- Strings to search for ---
    # We use regex patterns to be more robust
    # This pattern will match the line even if it has timestamps/etc. at the start
    sptp_pattern = re.compile(r'\[SPTP\] Timestamp:')
    raw_socket_pattern = re.compile(r'\[RawSocketEngine\] PACOTE ENVIADO PELA REDE')
    raw_sock_receive_pattern = re.compile(r'\[RawSocketEngine\] PACOTE RECEBIDO DA REDE.')
    
    # --- Counters ---
    sptp_count = 0
    raw_socket_send_count = 0
    raw_socket_receive_count = 0
    
    # Loop from vm_0.log to vm_4.log
    for i in range(5):
        log_file_name = f"vm_{i}.log"
        log_file_path = os.path.join(log_directory, log_file_name)
        
        try:
            # Open the file, ignoring potential unicode errors from crashes
            with open(log_file_path, 'r', encoding='utf-8', errors='ignore') as f:
                for line_number, line in enumerate(f):
                    # Check for SPTP packet processing
                    if sptp_pattern.search(line):
                        sptp_count += 1
                        
                    # Check for RawSocket sends
                    if raw_socket_pattern.search(line):
                        raw_socket_send_count += 1

                    # Check for RawSocket receives
                    if raw_sock_receive_pattern.search(line):
                        raw_socket_receive_count += 1
                        
        except Exception as e:
            print(f"Error reading {log_file_name}: {e}")
            
    # --- Print Final Results ---
    print(f"Number of packets sent to the network: {raw_socket_send_count}")
    print(f"Number of packets received through the network: {raw_socket_receive_count}") 
    print(f"Number of packets replicated to SPTP: {sptp_count}")

if __name__ == "__main__":
    try:
        # Get the absolute path of the script itself
        script_path = os.path.realpath(__file__)
        
        # Get the directory the script is in (e.g., .../project/tests)
        script_dir = os.path.dirname(script_path)
        
        # Get the parent directory (e.g., .../project)
        project_root = os.path.dirname(script_dir)
        
        # Join with the 'logs' directory
        log_dir = os.path.join(project_root, "logs")

        if not os.path.isdir(log_dir):
            print(f"Error: Could not find 'logs' directory at expected location: {log_dir}")
            sys.exit(1)
            
        parse_logs(log_dir)
        
    except Exception as e:
        print(f"An error occurred: {e}")
        sys.exit(1)
