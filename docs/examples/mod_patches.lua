local input = luabnm.mod({id="demo.input"})
local output = luabnm.mod({id="demo.output"})
local selector = "System.Int32"

output:patch("Training", "Speed", selector, {
    postfix = function(ctx)
        ctx.result = ctx.result * 2
    end
})

input:patch("Training", "Speed", selector, {
    before = {"demo.output"},
    prefix = function(ctx)
        ctx.state = ctx:get(1)
        ctx:set(1, ctx.state + 1)
    end,
    postfix = function(ctx)
        ctx.result = ctx.result + ctx.state
    end
})

function stop_speed_demo()
    input:unload()
    output:unload()
end
