
import argparse
import random

#etx_dict = {}

valid_channels_list = [36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 140, 144, 149, 153, 161, 165, 169]

def get_simtime(tx_duration, packet_size, interval, multiplication_factor=10000):
    simTimeUnit = (tx_duration) / (1000.0 * multiplication_factor)
    rate = ((packet_size * 8) / interval) / 1000000.0
    intervalPcktGeneration = (packet_size * 8) / (rate * 1000000.0)
    simTimeInterval = (intervalPcktGeneration / simTimeUnit) * 1000.0
    return simTimeInterval

def set_channel_and_flow_parameters(run, dir1, new_packet_size, new_interval, tx_duration):
    i = run

    chosen_channel={}

    new_lines = []
    with open(str(dir1)+"generated_topology_r"+str(i)+".ns3") as file:
        lines = file.readlines()
        ap_section = False
        flows_section = False
        for line in lines:
            if "APs" in line:
                print("IS AP SECTION")
                ap_section = True
                flows_section = False
                new_lines.append(line.strip())
            elif "Flows" in line:
                flows_section = True
                ap_section = False
                new_lines.append(line.strip())
            elif "Stations" in line:
                ap_section = False
                flows_section = False
                new_lines.append(line.strip())
            elif ap_section:
                ap, channel, x, y, z = line.split(" ")
                chosen_channel[ap] = str(valid_channels_list[random.randint(0, len(valid_channels_list) - 1)])
                replaced_line = ap + " " + chosen_channel[ap] + " " + x + " " + y + " " + z
                new_lines.append(replaced_line.strip())
            elif flows_section:
                src, dst, packet_size, interval = line.split(" ")
                replaced_flow = src + " " + dst + " " + str(new_packet_size) + " " + str(new_interval)
                new_lines.append(replaced_flow)
            else:
                new_lines.append(line.strip())

    with open(str(dir1)+"generated_5ghz_topology_r"+str(i)+".ns3", 'w') as target_ns3_file:
        for line in new_lines:
            target_ns3_file.write(str(line) + '\n')

    new_lines = []
    ap_section = False
    with open(str(dir1)+"auto_topology_r"+str(i)+".top") as file:
        lines = file.readlines()
        for line in lines:
            if "?" in line:
                sim_time = int(get_simtime(tx_duration, new_packet_size, new_interval))
                replaced_flow = line[:line.index("?")+1] + " " + str(sim_time) + " " + str(tx_duration) + " " + str(new_packet_size * 8)
                new_lines.append(replaced_flow)
            elif "APs" in line:
                ap_section = True
                #replaced_channel = line[:line.index(" ")+1] + " " + str(sim_time) + " " + str(tx_duration) + " " + str(packet_size)
                new_lines.append(line.strip())
            elif "Flows" in line or "Links" in line or "Stations" in line:
                ap_section = False
                new_lines.append(line.strip())
            elif ap_section:
                ap, channel = line.split(" ")
                replaced_line = ap + " " + chosen_channel[ap]
                new_lines.append(replaced_line.strip())
            else:
                new_lines.append(line.strip())

    with open(str(dir1)+"auto_5ghz_topology_r"+str(i)+".top", 'w') as target_top_file:
        for line in new_lines:
            target_top_file.write(str(line) + '\n')

    new_lines = []
    ap_section = False
    with open(str(dir1)+"auto_topology_r"+str(i)+".etx") as file:
        lines = file.readlines()
        for line in lines:
            if "?" in line:
                sim_time = int(get_simtime(tx_duration, new_packet_size, new_interval))
                replaced_flow = line[:line.index("?")+1] + " " + str(sim_time) + " " + str(tx_duration) + " " + str(new_packet_size * 8)
                new_lines.append(replaced_flow)
            elif "APs" in line:
                ap_section = True
                #replaced_channel = line[:line.index(" ")+1] + " " + str(sim_time) + " " + str(tx_duration) + " " + str(packet_size)
                new_lines.append(line.strip())
            elif "Flows" in line or "Links" in line or "Stations" in line:
                ap_section = False
                new_lines.append(line.strip())
            elif ap_section:
                ap, channel = line.split(" ")
                replaced_line = ap + " " + chosen_channel[ap]
                new_lines.append(replaced_line.strip())
            else:
                new_lines.append(line.strip())


    with open(str(dir1)+"auto_5ghz_topology_r"+str(i)+".etx", 'w') as target_etx_file:
        for line in new_lines:
            target_etx_file.write(str(line) + '\n')

parser = argparse.ArgumentParser(description='Get ETX from file and put it on a topology file')
requiredArgs = parser.add_argument_group('required arguments')
requiredArgs.add_argument('-d1', '--directory1', action='store', default="processed", dest='directory1',
                    help='Directory that contains the debug files.', required=True)
#requiredArgs.add_argument('-d2', '--directory2', action='store', default="processed", dest='directory2',
#                    help='Directory that contains the topology files.', required=True)
requiredArgs.add_argument('-p', '--packet_size', action='store', default=1000, type=int, dest='packet_size',
                    help='Specify new packet size (in bytes).', required=True)
requiredArgs.add_argument('-i', '--interval', action='store', default=0.004, type=float, dest='interval',
                    help='Specify inter-packet interval.', required=True)
requiredArgs.add_argument('-t', '--tx_duration', action='store', default=258, type=int, dest='tx_duration',
                    help='Specify frame TX duration (in ms)', required=True)
parser.add_argument('-n', '--numberOfFiles', action='store', default=None, type=int, dest='numberOfFiles',
                    help='Number of Files to process.')
parser.add_argument('-r', '--run', action='store', default=-1, type=int, dest='run',
                    help='Number of Files to process.')

#parser.add_argument('-k', '--kvalue', action='store', default=10, type=int, dest='kValue',
#                    help='Number of intervals to consider in the K-Most Crowded Random mode. Default: 10')
#parser.add_argument('-c', '--convert', action='store', default=-1, type=float, dest='convertTime',
#                    help='Convert mobility time interval to specified time, speeding up or slowing down mobility events.')
args = parser.parse_args()

if args.run >= 0:
    set_channel_and_flow_parameters(args.run, args.directory1, args.packet_size, args.interval, args.tx_duration)
else:
    for i in range(1, args.numberOfFiles + 1):
        set_channel_and_flow_parameters(i, args.directory1, args.packet_size, args.interval, args.tx_duration)
