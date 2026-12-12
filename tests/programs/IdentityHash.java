// expect: barely_pushed
// The JVM numbers objects the same way every time here, so this one does repeat.
import driftroom.*;
public class IdentityHash extends FlyerProgram {
    public void loop(Flyer me) { me.push(1e-12 * new Object().hashCode(), 0, 0); }
}
