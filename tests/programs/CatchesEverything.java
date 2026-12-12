// expect: never_finished
import driftroom.*;
public class CatchesEverything extends FlyerProgram {
    public void loop(Flyer me) {
        while (true) { // HERE
            try { me.push(0, 0, 0); } catch (Throwable t) { } // OR HERE
        }
    }
}
