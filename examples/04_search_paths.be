import bni

print("Before Libraries: " + bni.getlibdirs() + ", Count: " + str(bni.getlibdirs_len()))

# Replace search directories with one directory.
bni.setlibdir("./lib")

print("1. After Libraries: " + bni.getlibdirs() + ", Count: " + str(bni.getlibdirs_len()))

# Replace search directories with multiple directories.
bni.setlibdirs("./lib;/usr/lib;/opt/berry/lib")

print("2. After Libraries: " + bni.getlibdirs() + ", Count: " + str(bni.getlibdirs_len()))

# Append another directory.
bni.addlibdir(".")

print("3. After Libraries: " + bni.getlibdirs() + ", Count: " + str(bni.getlibdirs_len()))

# Load a library by name.
var math = bni.load("math-bni")

print("Name: " + bni.getname(math))
print("Version: " + bni.getversion(math))
var author = bni.getauthor(math)
print("Author: " + (author != nil ? str(author) : "(null)"))

print(math.add(100, 200))

def test_bni()
    print("math-bni: 2")
    var math = bni.load("math-bni")
    print(math.add(10, 20))
    print("math-bni: 2 end")
end

test_bni()