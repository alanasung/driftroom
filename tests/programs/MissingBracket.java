// expect: compile
import driftroom.*;
public class MissingBracket extends FlyerProgram {
    public void loop(Flyer me) {
        if (me.time() > 3) {
            me.push(0.1, 0, 0);
    }
}
