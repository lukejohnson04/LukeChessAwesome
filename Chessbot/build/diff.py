import pyperclip


def main():
    print("Trial perft set:")
    input()
    set_1 = pyperclip.paste()
    print("Stockfish perft set:")
    input()
    set_2 = pyperclip.paste()

    set_1 = set_1.splitlines()
    set_2 = set_2.splitlines()

    dict_1 = {}
    dict_2 = {}

    dataset_1 = [set_1,dict_1]
    dataset_2 = [set_2,dict_2]

    for set in [dataset_1, dataset_2]:
        for line in set[0]:
            line = line.strip()
            valid_line = False
            for i in range(len(line)):
                if line[i] == ":":
                    move = line[0:i]
                    valid_line = True
                    break
            if valid_line == False:
                continue

            ans = int(line[len(move)+1:].strip())
            set[1].update({move: ans})

    for key in dict_1:
        if dict_2[key] > dict_1[key]:
            print(key + " missing " + str(dict_2[key] - dict_1[key]))
        elif dict_2[key] < dict_1[key]:
            print(key + " extra " + str(dict_1[key] - dict_2[key]))

if __name__ == "__main__":
    main()