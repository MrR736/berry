import string
import bni

var math = bni.load("math-bni")

print("Name: " + bni.getname(math))
print("Version: " + bni.getversion(math))
print("Author: " + bni.getauthor(math))
print("Contributors 0: " + bni.getcontributor(math,0))
print("Contributors: " + bni.getcontributors(math))
print("Contributors Len: " + str(bni.getcontributors_len(math)))

print("--- Functions ---")

print(math.add(10, 20))
print(math.subtract(20, 5))
print(math.multiply(6, 7))
print(math.divide(100, 4))

print("--- Constants ---")

print(string.format('%.15f', math.pi))
print(string.format('%.15f', math.e))
print(string.format('%.15f', math.sqrt2))
print(math.answer)
print(math.enabled)
print(math.description)

print("--- Constant calculations ---")

print(string.format('%.15f', math.pi * 2))
print(string.format('%.15f', math.pi * math.pi))
print(string.format('%.15f', math.sqrt2 / 2))