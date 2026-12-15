import bni

var counter = bni.load("counter-bni")

print("Name: " + bni.getname(counter))
print("Version: " + bni.getversion(counter))
var author = bni.getauthor(counter)
print("Author: " + (author != nil ? str(author) : "(null)"))
print("Version Major: " + str(bni.getversion_major(counter)))
print("Version Minor: " + str(bni.getversion_minor(counter)))
print("Version Patch: " + str(bni.getversion_patch(counter)))

print(counter.increment())
print(counter.increment())
print(counter.increment())

print(counter.get())
print(counter.reset())