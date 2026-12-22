//! The root of the Zig server's tests (`zig build test`): the frame, the session core, and their comparison with
//! the C (layout_test.zig, with layout_test.c and src/srv/cm.c compiled in).

test {
    _ = @import("frame.zig");
    _ = @import("session.zig");
    _ = @import("layout_test.zig");
}
