import os, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
from canzone import clean
for args, want in [
    (("Goo Goo Dolls – Iris [Official Music Video] [4K Remaster]", "Goo Goo Dolls"), "Goo Goo Dolls – Iris"),
    (("Rebellion (Official Audio)", "Linkin Park"), "Linkin Park - Rebellion"),
    (("Believe (Live)", "Cher - Topic"), "Cher - Believe (Live)"),
    (("Linkin Park - Numb", "LinkinParkVEVO"), "Linkin Park - Numb"),
    (("[Official Video]", ""), "[Official Video]"), (("", "x"), ""), ((None, None), ""),
    (("Perché\nno; dai", ""), "Perché no; dai"), (("a" * 300, ""), "a" * 120)]:
    got = clean(*args); assert got == want, (args, got)
print("OK titoli")
