DoIncludeScript("vs_library", this);

function fn2() { print("2\n"); }
function fn3() { print("3\n"); }

print("1\n");
VS.EventQueue.AddEvent( fn2, 1.0, this );
VS.EventQueue.AddEvent( fn3, 2.0, this );
VS.EventQueue.CancelEventsByInput( fn2 );