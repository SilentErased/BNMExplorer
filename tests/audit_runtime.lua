-- Optional development-player tests. One AuditFixture must be active.
local report={}
local function check(label,fn)
    local ok,reason=pcall(fn)
    report[#report+1]={label,ok,reason}
    print(label,ok,reason)
end
local hits=probe.scan(123132)
local obj
for _,e in ipairs(hits) do
    if e.class_name=="AuditFixture" and e.field_name=="health" then obj=e:inspect() break end
end
assert(obj,"attach a fresh AuditFixture and run on the main thread")
local function counted(fn)
    local n=obj.hits
    fn()
    assert(obj.hits==n+1,"expected one execution")
end
check("exception",function() counted(function()
    local ok,err=pcall(function() obj:Fail() end)
    assert(not ok and tostring(err):find("fixture exception"))
end) end)
check("receiver",function()
    local n=obj.hits
    assert(not pcall(function() find_class("AuditFixture"):get_method("Increment",1)(3) end))
    assert(obj.hits==n)
    assert(find_class("AuditFixture"):StaticCount()==23)
end)
check("overload",function()
    assert(not pcall(function() obj:get_method("Pick",1) end))
    assert(not pcall(function() obj:Pick(5) end))
    counted(function() assert(obj:get_method("Pick","System.Int32")(5)==1) end)
end)
check("generic",function()
    assert(not pcall(function() obj:get_generic_method("Select",1) end))
    local open=obj:get_method("Select","System.Int32")
    assert(not pcall(function() open(5) end))
    counted(function() assert(open:make_generic("System.Int32")(5)==3) end)
end)
check("argument widths",function() counted(function() assert(obj:Widths(true,-7,1.5,1.25)) end) end)
check("unbox",function() counted(function() assert(obj:Negative()==-7) end) end)
check("override",function() counted(function() assert(obj:VirtualCount()==obj.hits) end) end)
check("property",function() assert(obj:get_field("HealthValue")==123132) end)
check("ref",function()
    local a=make_array("System.Int32",{9})
    -- The fixture requires a boxed value, not the array itself.
    local b=new_struct("System.Int32")
    counted(function() obj:Bump(b) end)
    assert(b:get_field("m_value")==1 and a[0]==9)
end)
check("struct and thread",function()
    local tr=obj.transform
    local prev=tr.position
    counted(function() obj:Place(vec3(2,3,4)) end)
    local current=tr.position
    tr.position=prev
    assert(current.x==2 and current.y==3 and current.z==4)
end)
check("managed string",function()
    local found=false
    for _,e in ipairs(probe.scan("sample","string")) do
        if e.field_name=="labelText" then found=true end
    end
    assert(found)
end)
return report
