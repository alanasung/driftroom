// expect: never_finished
import driftroom.*;
public class SpinsInConstructor extends FlyerProgram {
    int n = count(); // OR HERE
    static int count() { int i = 0; while (i >= 0) i = (i + 1) & 1023; return i; } // HERE
    public void loop(Flyer me) { }
}
