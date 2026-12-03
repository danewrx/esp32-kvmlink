import importlib.util
import unittest
from pathlib import Path
from urllib.parse import urlencode


source = Path(__file__).resolve().parents[1] / 'web/dev-server.py'
spec = importlib.util.spec_from_file_location('accounts_dev_server', source)
server = importlib.util.module_from_spec(spec)
spec.loader.exec_module(server)


class MockAccountsTests(unittest.TestCase):
    def setUp(self):
        # Existing installations can have a custom administrator name.
        self.board = server.MockBoard('existing-admin', 'admin-password')
        status, login = self.request('POST', '/api/login', password='admin-password')
        self.assertEqual(200, status)
        self.admin = login['token']

    def request(self, method, path, token=None, *, setup_code=None, **form):
        headers = {'Authorization': 'Bearer ' + token} if token else {}
        if setup_code is not None:
            headers['X-KVMLink-Setup-Code'] = setup_code
        return self.board.handle(method, path, {}, headers, urlencode(form).encode())

    def mode(self, enabled):
        self.assertEqual((200, {'multipleAccounts': enabled}), self.request(
            'PUT', '/api/account-mode', self.admin, enabled=str(enabled).lower()))

    def login_operator(self, name='guest', password='guest-password'):
        status, operator = self.request('POST', '/api/login', username=name, password=password)
        self.assertEqual(200, status)
        self.assertEqual('operator', operator['role'])
        return operator['token']

    def test_password_only_setup_creates_the_default_administrator(self):
        self.board.scenario['setup'] = 'claim'
        self.mode(True)
        self.assertEqual(202, self.request('POST', '/setup/api/save', setup_code=server.MOCK_SETUP_CODE,
                                           account_password='new-password',
                                           account_confirm='new-password')[0])
        self.assertEqual((200, {'multipleAccounts': False}), self.request('GET', '/api/account-mode'))
        status, login = self.request('POST', '/api/login', password='new-password')
        self.assertEqual(200, status)
        self.assertEqual(('admin', 'admin'), (login['user'], login['role']))

    def test_mode_requires_admin_and_pauses_existing_operators(self):
        self.assertEqual((200, {'multipleAccounts': False}), self.request('GET', '/api/account-mode'))
        self.assertEqual(401, self.request('PUT', '/api/account-mode', enabled='true')[0])
        self.assertEqual(409, self.request('GET', '/api/users', self.admin)[0])
        self.mode(True)
        self.assertEqual(400, self.request('POST', '/api/login', password='admin-password')[0])
        self.assertEqual(201, self.request('POST', '/api/users', self.admin, username='Guest', password='guest-password')[0])
        operator = self.login_operator()
        for method, path in (('GET', '/api/users'), ('PUT', '/api/account-mode'), ('GET', '/log'),
                             ('PUT', '/api/kvm'), ('POST', '/api/kvm/import'), ('GET', '/api/keys'), ('POST', '/api/keys')):
            with self.subTest(method=method, path=path):
                self.assertEqual(403, self.request(method, path, operator)[0])
        self.assertEqual(200, self.request('POST', '/action/pc1', operator)[0])
        self.mode(False)
        self.assertEqual(401, self.request('GET', '/api/session', operator)[0])
        self.assertEqual(401, self.request('POST', '/api/login', username='guest', password='guest-password')[0])
        self.assertEqual(200, self.request('POST', '/api/login', password='admin-password')[0])
        self.mode(True)
        self.assertEqual(401, self.request('GET', '/api/session', operator)[0])
        self.login_operator()

    def test_edit_and_delete_revoke_sessions_and_protect_admin(self):
        self.mode(True)
        self.assertEqual(201, self.request('POST', '/api/users', self.admin, username='guest', password='guest-password')[0])
        self.assertEqual(409, self.request('POST', '/api/users', self.admin, username='GUEST', password='guest-password')[0])
        operator = self.login_operator()
        self.assertEqual(200, self.request('PUT', '/api/users/guest', self.admin, username='new-name', password='updated-password')[0])
        self.assertEqual(401, self.request('GET', '/api/session', operator)[0])
        operator = self.login_operator('new-name', 'updated-password')
        self.assertEqual(200, self.request('DELETE', '/api/users/new-name', self.admin)[0])
        self.assertEqual(401, self.request('GET', '/api/session', operator)[0])
        self.assertEqual(403, self.request('DELETE', '/api/users/existing-admin', self.admin)[0])
        self.assertEqual((200, {'max': 8, 'users': [{'username': 'existing-admin', 'role': 'admin'}]}),
                         self.request('GET', '/api/users', self.admin))
