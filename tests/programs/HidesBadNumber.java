// expect: bad_number
import driftroom.*;
public class HidesBadNumber extends FlyerProgram {
    public void loop(Flyer me) {
        try {
            me.push(0.0 / 0.0, 0, 0); // HERE
        } catch (RuntimeException e) {
            me.push(0, 0, 0);
        }
    }
}
