import sys

n = int(sys.argv[1])    # how many tasks, example 6
m = n // 2              # half are in the line, half are loose

for i in range(n):      # make all the tasks
    print("T 1")

for i in range(m - 1):  # make the line: 0->1, 1->2, ...
    print("E", i, i + 1)

for i in range(m, n):   # backwards arrows: 3->0, 4->0, 5->0
    print("E", i, 0)