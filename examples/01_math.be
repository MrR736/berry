import bni

var math = bni.load("math-bni")
var std = bni.load("std-bni")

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

std.printf("%.15f\n",math.pi)
std.printf("%.15f\n",math.e)
std.printf("%.15f\n",math.sqrt2)
print(math.answer)
print(math.enabled)
print(math.description)

print("--- Constant calculations ---")

std.printf("%.15f\n",math.pi * 2)
std.printf("%.15f\n",math.pi * math.pi)
std.printf("%.15f\n",math.sqrt2 / 2)