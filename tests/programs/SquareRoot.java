// expect: bad_number
import driftroom.*;
public class SquareRoot extends FlyerProgram {
    public void loop(Flyer me) {
        double v = Math.sqrt(me.goal().x - 100);
        me.turn(0, v, 0); // HERE
    }
}
