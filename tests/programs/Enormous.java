// expect: bad_number
import driftroom.*;
public class Enormous extends FlyerProgram {
    public void loop(Flyer me) {
        me.push(1e300, 0, 0); // HERE
    }
}
