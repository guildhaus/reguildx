//! The root of the Zig server's tests (`zig build test`): the frame, the session core, the link, the shell's pure
//! parts, and their records compared with the C's (layout_test.zig, with layout_test.c compiled in).

test {
    _ = @import("frame.zig");
    _ = @import("session.zig");
    _ = @import("link.zig");
    _ = @import("address.zig");
    _ = @import("portmap.zig");
    _ = @import("shell.zig");
    _ = @import("layout_test.zig");
}
