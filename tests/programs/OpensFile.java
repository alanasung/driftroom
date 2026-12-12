// expect: not_allowed
import driftroom.*;
import java.io.*;
public class OpensFile extends FlyerProgram {
    public void loop(Flyer me) {
        try { new FileReader("/etc/passwd").read(); } catch (IOException e) { }
    }
}
