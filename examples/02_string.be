import bni

var bstr = bni.load("string-bni")

print("Name: " + bni.getname(bstr))
print("Version: " + bni.getversion(bstr))
var author = bni.getauthor(bstr)
print("Author: " + (author != nil ? str(author) : "(null)"))
print("Version Major: " + str(bni.getversion_major(bstr)))
print("Version Minor: " + str(bni.getversion_minor(bstr)))
print("Version Patch: " + str(bni.getversion_patch(bstr)))

print(bstr.strlen("Hello Berry"))
print(bstr.upper("Hello Berry"))
print(bstr.lower("HELLO BERRY"))