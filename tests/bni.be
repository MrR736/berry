import bni

var math = bni.load("math-bni")
var add = math.add

math = nil

# The library should remain loaded while add retains its owner.
print(add(10, 20))

add = nil

# Trigger GC here using Berry's GC API.