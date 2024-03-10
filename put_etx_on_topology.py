
import argparse

etx_dict = {}

def convert_to_etx(run, dir1, dir2):
    i = run
    with open(str(dir1)+"debug_log_ns3_r"+str(i)+".txt") as file:
        lines = file.readlines()
        for line in lines:
            if "ETX:" in line:
                #//dst = int(line[line.index("-> ")+3:line.index("-> ")+21].translate(None, ": "), 16) - 1
                #src = int(line[0:18].translate(None, ": "), 16) - 1
                dst = int(line[line.index("-> ")+3:line.index("-> ")+21].translate(str.maketrans('','',": ")), 16) - 1
                src = int(line[0:18].translate(str.maketrans('','',": ")), 16) - 1
                etx = float(line[line.index('ETX:') + 4:line.index('SAMPLES')].strip())
                print("SRC: ",src, "DST: ", dst, "ETX: ", etx)
                etx_dict[(src,dst)] = etx
                etx_dict[(dst,src)] = etx

    new_lines = []
    stop = False
    with open(str(dir2)+"auto_topology_r"+str(i)+".top") as file:
        lines = file.readlines()
        for line in lines:
            if "Stations" in line:
                stop = True
                new_lines.append(line.strip())
            elif "Links" not in line and not stop:
                s = line.split(" ")
                txt = "{src:d} {dst:d} {etx:.6f}".format(src=int(s[0]), dst=int(s[1]), etx=etx_dict[(int(s[0]), int(s[1]))])
                new_lines.append(txt)
            else:
                new_lines.append(line.strip())

    with open(str(dir2)+"auto_topology_r"+str(i)+".etx", 'w') as target_file:
        for line in new_lines:
            target_file.write(str(line) + '\n')

parser = argparse.ArgumentParser(description='Get ETX from file and put it on a topology file')
requiredArgs = parser.add_argument_group('required arguments')
requiredArgs.add_argument('-d1', '--directory1', action='store', default="processed", dest='directory1',
                    help='Directory that contains the debug files.', required=True)
requiredArgs.add_argument('-d2', '--directory2', action='store', default="processed", dest='directory2',
                    help='Directory that contains the topology files.', required=True)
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
    convert_to_etx(args.run, args.directory1, args.directory2)
else:
    for i in range(1, args.numberOfFiles + 1):
        convert_to_etx(i, args.directory1, args.directory2)