#
# This file is released under the terms of the NASA Open Source Agreement (NOSA)
# version 1.3 as detailed in the LICENSE file which accompanies this software.
#
# The generated header is current: it records the SHA-1 of its inputs, the NHANES files and the program, which must
# be those of the files here.  Regenerate with human_ecdf.py when it fails.
#
#     python3 -m pytest src/geom_core/humanecdf/tests
#

import hashlib
import os
import re

HERE = os.path.dirname( os.path.abspath( __file__ ) )
GEOM_CORE = os.path.dirname( os.path.dirname( HERE ) )


def test_the_distributions_are_current():
    with open( os.path.join( GEOM_CORE, 'HumanECDFData.h' ) ) as f:
        head = f.read( 8192 )
    found = re.findall( r'// Input (\S+) SHA-1 ([0-9a-f]{40})', head )
    assert len( found ) == 5, 'HumanECDFData.h records %d inputs, not the data files and the program' % len( found )
    for name, digest in found:
        with open( os.path.join( GEOM_CORE, name ), 'rb' ) as f:
            assert hashlib.sha1( f.read() ).hexdigest() == digest, 'HumanECDFData.h is stale: %s changed' % name
